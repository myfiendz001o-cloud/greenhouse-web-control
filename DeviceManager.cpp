#include "DeviceManager.h"
#define IDX_SOI_SAMPLE_1   10
#define IDX_SOI_SAMPLE_3   12
#define IDX_SOI_FILL_2     14
#define IDX_PUMP_SOI       18

// ==========================================
//  HEATER INTERRUPT SECTION (Global Scope)
// ==========================================

volatile bool g_timer1Armed = false;
volatile bool g_timer2Armed = false;

volatile int g_power1 = 0;
volatile int g_delay1 = 0;
volatile bool g_fire1 = false;
hw_timer_t *timer1 = NULL;

volatile int g_power2 = 0;
volatile int g_delay2 = 0;
volatile bool g_fire2 = false;
hw_timer_t *timer2 = NULL;


// ISR Functions 
void IRAM_ATTR onTimer1() {
  if (g_fire1) {
    digitalWrite(HEATER1_PIN, HIGH);
    ets_delay_us(10);
    digitalWrite(HEATER1_PIN, LOW);
    g_fire1 = false;
    g_timer1Armed = false; 
  }
}

void IRAM_ATTR onTimer2() {
  if (g_fire2) {
    digitalWrite(HEATER2_PIN, HIGH);
    ets_delay_us(10);
    digitalWrite(HEATER2_PIN, LOW);
    g_fire2 = false;
    g_timer2Armed = false; 
  }
}

void IRAM_ATTR onZeroCross() {

  // Heater 1
  if (g_power1 > 0 && g_power1 < 100 && !g_timer1Armed) {
    timerWrite(timer1, 0);
    timerAlarmWrite(timer1, g_delay1, false);
    timerAlarmEnable(timer1);
    g_timer1Armed = true;
    g_fire1 = true;
  }

  // Heater 2
  if (g_power2 > 0 && g_power2 < 100 && !g_timer2Armed) {
    timerWrite(timer2, 0);
    timerAlarmWrite(timer2, g_delay2, false);
    timerAlarmEnable(timer2);
    g_timer2Armed = true;
    g_fire2 = true;
  }
}

bool DeviceManager::isAnySOIActive() {
    return  devices[IDX_SOI_SAMPLE_1].lastState ||
            devices[IDX_SOI_SAMPLE_3].lastState ||
            devices[IDX_SOI_FILL_2].lastState;
}

void DeviceManager::begin() {
    Serial.println("DeviceManager: Init...");

    Wire.begin(I2C_SDA, I2C_SCL);
    // *** SETUP RTC ***
    setupRTC();
    // 3. Setup Sensors (เพิ่มใหม่)
    pinMode(PH_PIN, INPUT);
    pinMode(TDS_PIN, INPUT);
    
    // Setup BH1750 (Light)
    if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, BH1750_ADDR)) {
        Serial.println("[Sensor] BH1750 Found");
    } else {
        Serial.println("[Sensor] BH1750 NOT Found!");
    }

    // Setup PWM PUMP
    pinMode(PUMP_PIN, OUTPUT);
    ledcSetup(PUMP_PWM_CHANNEL, PUMP_PWM_FREQ, PUMP_PWM_RES);
    ledcAttachPin(PUMP_PIN, PUMP_PWM_CHANNEL);
    updatePumpPWM(); 

    // Setup PWM FAN
    pinMode(FAN_PIN, OUTPUT);
    ledcSetup(FAN_PWM_CHANNEL, PUMP_PWM_FREQ, FAN_PWM_RES); 
    ledcAttachPin(FAN_PIN, FAN_PWM_CHANNEL);
    updateFanPWM(); 
    
    // *** SETUP HEATER (เพิ่มใหม่) ***
    Serial.println("Setting up Heaters...");
    // Output Pins
    pinMode(HEATER1_PIN, OUTPUT);
    pinMode(HEATER2_PIN, OUTPUT);
    digitalWrite(HEATER1_PIN, LOW);
    digitalWrite(HEATER2_PIN, LOW);
    
    // Input Pins (Zero Cross)
    //pinMode(ZCD1_PIN, INPUT_PULLUP);
    pinMode(ZCD2_PIN, INPUT_PULLUP);

    // Timer 1 (Heater 1)
    timer1 = timerBegin(0, 80, true);
    timerAttachInterrupt(timer1, &onTimer1, true);

    // Timer 2 (Heater 2)
    timer2 = timerBegin(1, 80, true);
    timerAttachInterrupt(timer2, &onTimer2, true);

    // Attach Interrupts แยกกัน
    //attachInterrupt(digitalPinToInterrupt(ZCD1_PIN), onZeroCross1, RISING);
    attachInterrupt(digitalPinToInterrupt(ZCD2_PIN), onZeroCross, RISING);

    // Default OFF
    updateHeaterHardware(1);
    updateHeaterHardware(2);

    // Modbus Setup
    // *** แก้จุดที่ 1: เพิ่มเวลา Timeout เผื่อบอร์ด Relay ตอบช้า ***
    ModbusRTUClient.setTimeout(50); // เพิ่มจาก 200 เป็น 500 ms หรือ 1000 ถ้าสายยาว
    
    if (!ModbusRTUClient.begin(9600)) {
        Serial.println("Failed to start Modbus RTU!");
    } else {
        Serial.println("Modbus RTU Started");
    }

    initDefaultSettings(); // โหลดค่าเริ่มต้น
}

// ==========================================
//  SENSOR READING LOGIC (เพิ่มใหม่)
// ==========================================

float DeviceManager::getPH() {
    // Logic จากเพื่อน: อ่าน 100 ครั้ง หาค่าเฉลี่ย
    long sum = 0;
    for (int i = 0; i < 50; i++) { // ลดเหลือ 50 รอบ เพื่อไม่ให้บล็อกระบบนานเกินไป
        sum += analogRead(PH_PIN);
       // delay(1); // ลด delay เป็น 1ms
    }
    int analog = sum / 50;
    float ph = 0;

    // สูตรปรับค่า pH ตามช่วง (จากโค้ดเพื่อน)
    if (analog >= 3500) {
        ph = -0.00616 * analog + 27.26; // ช่วง pH ต่ำ (3-5)
    } else if (analog >= 3080) {
        ph = -0.00390 * analog + 19.47; // ช่วงกลาง (5-8)
    } else {
        ph = -0.00719 * analog + 30.18; // ช่วงสูง (8-10)
    }
    
    // Clamp ค่าไม่ให้หลุดโลก
    if(ph < 0) ph = 0;
    if(ph > 14) ph = 14;

    return ph;
}

float DeviceManager::getTDS(float temperature) {
    // Logic จากเพื่อน: Median Filter + Temperature Compensation
    const int SCOUNT = 30;
    int analogBuffer[SCOUNT];
    int analogBufferTemp[SCOUNT];

    // อ่านค่า SCOUNT ครั้ง (แบบรัวๆ)
    for(int i=0; i<SCOUNT; i++) {
        analogBuffer[i] = analogRead(TDS_PIN);
        //delay(2); // เว้นระยะนิดนึง
    }

    // Copy เพื่อไปเรียงลำดับ
    for(int i=0; i<SCOUNT; i++) {
        analogBufferTemp[i] = analogBuffer[i];
    }

    // คำนวณ Median
    float averageVoltage = getMedianNum(analogBufferTemp, SCOUNT) * (float)3.3 / 4096.0;

    // ชดเชยอุณหภูมิ (สูตรจากเพื่อน)
    float compensationCoefficient = 1.0 + 0.02 * (temperature - 25.0);
    float compensationVoltage = averageVoltage / compensationCoefficient;

    // แปลงเป็น TDS
    float tdsValue = (133.42 * pow(compensationVoltage, 3) - 255.86 * pow(compensationVoltage, 2) + 857.39 * compensationVoltage) * 0.5;

    return tdsValue;
}

float DeviceManager::getLux() {
    float lux = lightMeter.readLightLevel();
    if (lux < 0) return 0;
    return lux;
}

// Helper Function: Median Algorithm (จากโค้ดเพื่อน)
int DeviceManager::getMedianNum(int bArray[], int iFilterLen) {
    int bTab[iFilterLen];
    for (byte i = 0; i < iFilterLen; i++)
        bTab[i] = bArray[i];
    
    int i, j, bTemp;
    for (j = 0; j < iFilterLen - 1; j++) {
        for (i = 0; i < iFilterLen - j - 1; i++) {
            if (bTab[i] > bTab[i + 1]) {
                bTemp = bTab[i];
                bTab[i] = bTab[i + 1];
                bTab[i + 1] = bTemp;
            }
        }
    }
    if ((iFilterLen & 1) > 0) {
        bTemp = bTab[(iFilterLen - 1) / 2];
    } else {
        bTemp = (bTab[iFilterLen / 2] + bTab[iFilterLen / 2 - 1]) / 2;
    }
    return bTemp;
}

// *** เพิ่มฟังก์ชัน RTC ***
void DeviceManager::setupRTC() {
    if (!rtc.begin()) {
        Serial.println("Couldn't find RTC");
        Serial.flush();
    }
    
    if (rtc.lostPower()) {
        Serial.println("RTC lost power, let's set the time!");
        // ถ้าถ่านหมด หรือเปิดครั้งแรก ให้ตั้งเป็นเวลาตอนคอมไพล์โค้ด
        rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }
}

DateTime DeviceManager::getCurrentTime() {
    return rtc.now();
}

void DeviceManager::setDateTime(int y, int m, int d, int h, int min, int s) {
    rtc.adjust(DateTime(y, m, d, h, min, s));
    Serial.printf("Time Updated: %04d/%02d/%02d %02d:%02d:%02d\n", y, m, d, h, min, s);
}

void DeviceManager::initDefaultSettings() {
    for(int i=0; i<3; i++) {
        m_pots[i] = { 
            false, // isActive = false (เริ่มมายังไม่ปลูก)
            0,     // currentDay
            45,    // harvestDays
            6.0, 6.5, 
            1.2, 1.6, 
            14, 
            // Time Default
            480, 540, 960, 1020,
            480, 540, 960, 1020,
            480, 540, 960, 1020
        };
    }
    m_global = { 
        true, // isSystemRun = true (เปิดระบบไว้ก่อน)
        25.0, 32.0, 60.0, 80.0, 
        480, 1080, 0, 0, 2 
    };
}

// *** ฟังก์ชันยกเลิกการปลูก ***
void DeviceManager::cancelPlanting(int potIndex) {
    if(potIndex >= 1 && potIndex <= 3) {
        m_pots[potIndex-1].isActive = false;
        m_pots[potIndex-1].currentDay = 0;
        Serial.printf("Pot %d: Planting Canceled (Empty)\n", potIndex);
    }
}

// // *** เพิ่มฟังก์ชัน Reset Day (Start Planting) ***
// void DeviceManager::resetPotDays(int potIndex) {
//     if(potIndex >= 1 && potIndex <= 3) {
//         m_pots[potIndex-1].currentDay = 0; // เริ่มนับ 0 หรือ 1 ตามต้องการ
//         Serial.printf("Pot %d: Start Planting (Day Reset)\n", potIndex);
//     }
// }

// *** Settings Implementation ***
PotConfig DeviceManager::getPotConfig(int potIndex) {
    if(potIndex < 1 || potIndex > 3) return m_pots[0];
    return m_pots[potIndex-1];
}

void DeviceManager::setPotConfig(int potIndex, PotConfig config) {
    if(potIndex >= 1 && potIndex <= 3) {
        // เช็คว่าถ้าเดิม "ไม่ได้ปลูก" (isActive=false) 
        // แล้วมีการบันทึกค่าเข้ามาใหม่ -> ถือว่า "เริ่มปลูก" (Start Planting)
        if (m_pots[potIndex-1].isActive == false) {
            config.isActive = true;
            config.currentDay = 1; // เริ่มนับวันที่ 1
            Serial.printf("Pot %d: New Config detected -> Auto Start Planting!\n", potIndex);
        }
        
        m_pots[potIndex-1] = config;
    }
}

GlobalConfig DeviceManager::getGlobalConfig() {
    return m_global;
}

void DeviceManager::setGlobalConfig(GlobalConfig config) {
    m_global = config;
}

String DeviceManager::minutesToTime(int minutes) {
    int h = minutes / 60;
    int m = minutes % 60;
    char buf[6];
    sprintf(buf, "%02d:%02d", h, m);
    return String(buf);
}

// ====== Modbus Logic ======
void DeviceManager::setRelay(int deviceIndex, bool state) {
    if (deviceIndex < 0 || deviceIndex >= DEVICE_COUNT) return;
    
    // *** เพิ่มตรงนี้: ถ้าสถานะเดิมเหมือนค่าที่จะสั่ง ไม่ต้องส่ง Modbus ให้เสียเวลา ***
    if (devices[deviceIndex].lastState == (state ? 1 : 0)) return; 
    
    byte slaveID = devices[deviceIndex].slaveID;
    int relayAddr = devices[deviceIndex].relayAddress;
    uint16_t value = state ? 0x0100 : 0x0200; 

    devices[deviceIndex].lastState = state ? 1 : 0;
    
    // === SOI → Pump logic ===
    if (
        deviceIndex == IDX_SOI_SAMPLE_1 ||
        deviceIndex == IDX_SOI_SAMPLE_3 ||
        deviceIndex == IDX_SOI_FILL_2
    ) {
        bool pumpShouldRun = isAnySOIActive();
        setRelay(IDX_PUMP_SOI, pumpShouldRun);
    }

    // สั่งงาน Modbus
    if (!ModbusRTUClient.holdingRegisterWrite(slaveID, relayAddr, value)) {
        Serial.print("Failed to control (but state updated) ");
        Serial.print(devices[deviceIndex].name);
        Serial.print(" Error: ");
        Serial.println(ModbusRTUClient.lastError());
    } else {
        Serial.printf("Relay %s (Addr %d) -> %s\n", devices[deviceIndex].name, relayAddr, state ? "ON" : "OFF");
    }
}

bool DeviceManager::getRelayState(int deviceIndex) {
    if (deviceIndex < 0 || deviceIndex >= DEVICE_COUNT) return false;
    return (devices[deviceIndex].lastState == 1);
}

// ... (ส่วน Pump/Fan เหมือนเดิม ไม่ต้องแก้) ...
void DeviceManager::setPump(int percent, bool onOff) {
    m_pumpPercent = percent;
    m_pumpOn = onOff;
    updatePumpPWM();
}

void DeviceManager::updatePumpPWM() {
    if (!m_pumpOn) {
        ledcWrite(PUMP_PWM_CHANNEL, 0);
    } else {
        int dutyCycle = map(m_pumpPercent, 0, 100, 0, 255);
        ledcWrite(PUMP_PWM_CHANNEL, dutyCycle);
        Serial.printf("Pump ON: %d%% (Duty: %d)\n", m_pumpPercent, dutyCycle);
    }
}

void DeviceManager::setFan(int percent, bool onOff) {
    m_fanPercent = percent;
    m_fanOn = onOff;
    updateFanPWM();
}

void DeviceManager::updateFanPWM() {
    if (!m_fanOn) {
        ledcWrite(FAN_PWM_CHANNEL, 0);
    } else {
        int dutyCycle = 0;
        if (m_fanPercent <= 0) {
            dutyCycle = 0;
        } else {
            dutyCycle = map(m_fanPercent, 1, 100, 30, 150);
        }
        ledcWrite(FAN_PWM_CHANNEL, dutyCycle);
        Serial.printf("Fan ON: %d%% (Duty: %d)\n", m_fanPercent, dutyCycle);
    }
}

// ==========================================
//  HEATER LOGIC
// ==========================================

void DeviceManager::setHeater(int index, int percent, bool onOff) {
    // อัปเดตตัวแปรของ Class (Logic State)
    if (index == 1) {
        m_heater1Percent = percent;
        m_heater1On = onOff;
        updateHeaterHardware(1);
    } else if (index == 2) {
        m_heater2Percent = percent;
        m_heater2On = onOff;
        updateHeaterHardware(2);
    }
}

// แปลง Logic State เป็น Hardware Control (ตาม Loop ของโค้ดเทส)
void DeviceManager::updateHeaterHardware(int index) {
    int percent = (index == 1) ? m_heater1Percent : m_heater2Percent;
    bool isOn = (index == 1) ? m_heater1On : m_heater2On;

    // ถ้าสั่งปิด ให้คิดว่า Power = 0
    if (!isOn) percent = 0;
    
    // Clamp 0-100
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    // Hardware Logic
    bool fanState = (percent > 0);
    
    if (index == 1) {
        setRelay(16, fanState);
        g_power1 = percent; // ส่งค่าไปให้ตัวแปร Global ที่ ISR ใช้
        if (g_power1 == 100) {
            timerAlarmDisable(timer1);
            digitalWrite(HEATER1_PIN, HIGH); // เปิดเต็มที่
        } else if (g_power1 == 0) {
            timerAlarmDisable(timer1);
            digitalWrite(HEATER1_PIN, LOW);  // ปิดสนิท
        } else {
            // คำนวณ Delay (Map 1-99% -> 8800-100us)
            g_delay1 = map(g_power1, 1, 99, 8800, 100);
            digitalWrite(HEATER1_PIN, LOW);  // รอ Triac ยิงตาม Timer
        }
        Serial.printf("Heater 1: %s (%d%%)\n", isOn ? "ON" : "OFF", g_power1);
    } 
    else if (index == 2) {
        setRelay(17, fanState);
        g_power2 = percent;
        if (g_power2 == 100) {
            timerAlarmDisable(timer2);
            digitalWrite(HEATER2_PIN, HIGH);
        } else if (g_power2 == 0) {
            timerAlarmDisable(timer2);
            digitalWrite(HEATER2_PIN, LOW);
        } else {
            g_delay2 = map(g_power2, 1, 99, 8800, 100);
            digitalWrite(HEATER2_PIN, LOW);
        }
        Serial.printf("Heater 2: %s (%d%%)\n", isOn ? "ON" : "OFF", g_power2);
    }
}

bool DeviceManager::getHeaterState(int index) {
    if (index == 1) return m_heater1On;
    if (index == 2) return m_heater2On;
    return false;
}

int DeviceManager::getHeaterPercent(int index) {
    if (index == 1) return m_heater1Percent;
    if (index == 2) return m_heater2Percent;
    return 0;
}

