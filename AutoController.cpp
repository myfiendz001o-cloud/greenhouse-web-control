#include "AutoController.h"

AutoController::AutoController(DeviceManager& manager, SystemState& state)
    : m_manager(manager), m_state(state), m_dht(DHT_PIN) 
{
}

void AutoController::run() {
    GlobalConfig config = m_manager.getGlobalConfig();

    // 1. อ่านค่า DHT22 ทุก 2 วินาที (อุณหภูมิ/ความชื้น)
    static unsigned long lastRead = 0;
    if (millis() - lastRead > 2000) { 
        checkSensors();
        lastRead = millis();
    }

    // 2. เช็คเงื่อนไข Auto
    if (config.isSystemRun && !m_state.isManualMode) {
        m_state.isAutoMode = true;
        
        processSchedule(); 

        // 3. อ่านค่าหนักๆ (pH/TDS) และ Debug ทุก 5 วินาที
        static unsigned long lastPrint = 0;
        if (millis() - lastPrint > 5000) {
            // อ่านค่า Sensor ที่กินเวลาโหลดสูงตรงนี้
            m_state.sensorValues[2] = m_manager.getPH();
            m_state.sensorValues[3] = m_manager.getTDS(m_state.sensorValues[0]);

            // แล้วค่อย Print ค่าที่เพิ่งอัปเดตออกมา
            Serial.printf("[Auto] Pot%d NutState:%d | T:%.1f H:%.1f | Lux:%.0f | pH:%.1f | TDS:%.0f\n", 
                          m_currentPot, m_nutState,
                          m_state.sensorValues[0], m_state.sensorValues[1],
                          m_manager.getLux(),
                          m_state.sensorValues[2], m_state.sensorValues[3]);

            lastPrint = millis();
        }
    } else {
        m_state.isAutoMode = false;
    }
}

void AutoController::checkSensors() {
    float t = m_dht.getTemperature();
    float h = m_dht.getHumidity();
    if (m_dht.getLastError() == m_dht.OK) {
        m_state.sensorValues[0] = t; 
        m_state.sensorValues[1] = h; 
        
    }
}

// ==========================================
//  1. MASTER SCHEDULE (Global Timer)
// ==========================================
void AutoController::processSchedule() {
    GlobalConfig cfg = m_manager.getGlobalConfig();
    DateTime now = m_manager.getCurrentTime();
    int currentMins = (now.hour() * 60) + now.minute();
    
    // เช็คช่วงเวลาหลัก (Master Time)
    bool isGlobalWorking = false;
    if (isTimeInRange(cfg.onTime1, cfg.offTime1, currentMins)) isGlobalWorking = true;
    if (isTimeInRange(cfg.onTime2, cfg.offTime2, currentMins)) isGlobalWorking = true;

    if (isGlobalWorking) {
        // === ในเวลาทำการ ===
        processEnvironment(); // 1. คุมสภาพแวดล้อม (Fan/Pump/Heater)
        processPotLights();   // 2. คุมไฟ (Light 1-3) *แก้ใหม่ให้ไปคุมข้างใน*
        processNutrients();   // 3. คุมปุ๋ย
    } 
    else {
        // === นอกเวลาทำการ (ปิดหมด) ===
        m_manager.setRelay(0, false); // ปิดไฟตรวจ (ถ้ามี) หรืออื่นๆ
        
        // ปิดไฟปลูกแยกกระถาง
        m_manager.controlLight(1, false);
        m_manager.controlLight(2, false);
        m_manager.controlLight(3, false);

        // Force Stop Env
        m_manager.setFan(0, false);
        m_manager.setPump(0, false);
        m_manager.setHeater(1, 0, false);
        m_manager.setHeater(2, 0, false);
        
        // Reset Nutrient State
        m_nutState = NUT_IDLE;
        m_manager.controlSampleSolenoid(1, false);
        m_manager.controlSampleSolenoid(2, false);
        m_manager.controlSampleSolenoid(3, false);
        m_manager.controlFillSolenoid(1, false);
        m_manager.controlFillSolenoid(2, false);
        m_manager.controlFillSolenoid(3, false);
    }
}

// ==========================================
//  2. ENVIRONMENT CONTROL
// ==========================================
void AutoController::processEnvironment() {
    GlobalConfig cfg = m_manager.getGlobalConfig();
    float t = m_state.sensorValues[0];
    float h = m_state.sensorValues[1];
    
    if (t == 0.0 && h == 0.0) return; // Sensor Error Safety

    int fanSpeed = 0;
    bool pumpOn = false;
    int heaterPower = 0; 

    // Logic เดิม (Temp Only / Humid Only / Both)
    if (cfg.controlMode == 0) { // Temp Only
        if (t > cfg.tempMax) { fanSpeed = 100; pumpOn = true; } 
        else if (t < cfg.tempMin) {
            heaterPower = (cfg.tempMin - t > 2.0) ? 100 : 50; 
        }
    }
    else if (cfg.controlMode == 1) { // Humid Only
        if (h > cfg.humidMax) { fanSpeed = 80; pumpOn = false; } 
        else if (h < cfg.humidMin) { fanSpeed = 40; pumpOn = true; }
    }
    else if (cfg.controlMode == 2) { // Both
        if (t > cfg.tempMax) { fanSpeed = 100; pumpOn = true; }
        else if (t < cfg.tempMin) {
            fanSpeed = 0; pumpOn = false;
            heaterPower = (cfg.tempMin - t > 2.0) ? 100 : 50;
        } else { // Temp OK check Humid
            if (h > cfg.humidMax) { fanSpeed = 60; pumpOn = false; }
            else if (h < cfg.humidMin) { fanSpeed = 30; pumpOn = true; }
        }
    }

    m_manager.setFan(fanSpeed, (fanSpeed > 0));
    m_manager.setPump(100, pumpOn);
    m_manager.setHeater(1, heaterPower, (heaterPower > 0));
    m_manager.setHeater(2, heaterPower, (heaterPower > 0));
}

// ==========================================
//  3. LIGHT CONTROL (Lux + Duration + Pot Time)
// ==========================================
void AutoController::processPotLights() {
    DateTime now = m_manager.getCurrentTime();
    int currentMins = (now.hour() * 60) + now.minute();
    float currentLux = m_manager.getLux();

    // 1. Reset Counter เมื่อขึ้นวันใหม่
    if (m_lastDay != now.day()) {
        m_accumulatedLightMins[0] = 0;
        m_accumulatedLightMins[1] = 0;
        m_accumulatedLightMins[2] = 0;
        m_lastDay = now.day();
        Serial.println("[Auto] New Day: Reset Light Counters");
    }

    // 2. คำนวณเวลาที่ผ่านไปเพื่อสะสมค่า (Accumulate)
    unsigned long nowMillis = millis();
    float minutePassed = (nowMillis - m_lastLightCheck) / 60000.0;
    if (minutePassed > 10.0) minutePassed = 0; // กันค่าเพี้ยนตอนเริ่มระบบใหม่ๆ
    m_lastLightCheck = nowMillis;

    // 3. วนลูป 3 กระถาง
    for (int i = 1; i <= 3; i++) {
        PotConfig cfg = m_manager.getPotConfig(i);
        
        // ถ้าไม่ได้ปลูก (Inactive) -> ปิดไฟจบ
        if (!cfg.isActive) {
            m_manager.controlLight(i, false);
            continue;
        }

        // ถ้าปลูก: นับเวลาแสงสะสม (ถ้าไฟเปิดอยู่ หรือ แสงธรรมชาติแรงพอ)
        // (สมมติ > 2000 lux คือพืชได้แสงพอแล้ว ก็นับเวลาให้ด้วย)
        bool isLightOn = m_manager.getRelayState( (i==1)?6 : (i==2)?5 : 7 ); // เช็คสถานะ Relay ไฟ (Map Index ตาม DeviceManager)
        
        if (isLightOn || currentLux >= 2000) {
            m_accumulatedLightMins[i-1] += minutePassed;
        }

        // --- ตัดสินใจว่าจะเปิดไฟไหม ---
        bool shouldTurnOn = false;

        // เช็คเงื่อนไข Device Time (ต้องอยู่ในช่วงเวลาที่กำหนดของกระถางนั้น)
        bool inDeviceTime = isTimeInRange(cfg.dev_t1_start, cfg.dev_t1_end, currentMins) ||
                            isTimeInRange(cfg.dev_t2_start, cfg.dev_t2_end, currentMins);

        if (inDeviceTime) {
            // เช็คว่าแสงครบโควต้าหรือยัง (Light Duration เป็นชั่วโมง -> คูณ 60 เป็นนาที)
            if (m_accumulatedLightMins[i-1] < (cfg.lightDuration * 60)) {
                // แสงยังไม่ครบ -> เช็ค Lux
                if (currentLux < 2000) {
                    // แสงน้อย -> เปิดไฟช่วย
                    shouldTurnOn = true;
                } else {
                    // แสงแดดแรงพอแล้ว -> ปิดไฟ (ประหยัดไฟ)
                    shouldTurnOn = false; 
                }
            } else {
                // แสงครบโควต้าแล้ว -> ปิดไฟ
                shouldTurnOn = false;
            }
        } else {
            // อยู่นอกช่วงเวลา Device Time -> ปิดไฟ (แม้แสงจะไม่ครบก็ต้องปิด ตามโจทย์)
            shouldTurnOn = false;
        }

        m_manager.controlLight(i, shouldTurnOn);
    }
}

// ==========================================
//  4. NUTRIENTS CONTROL (pH/EC + Schedule)
// ==========================================
void AutoController::processNutrients() {
    unsigned long currentMillis = millis();
    DateTime now = m_manager.getCurrentTime();
    int currentMins = (now.hour() * 60) + now.minute();

    switch (m_nutState) {
        case NUT_IDLE: {
            // วนเช็คกระถางถัดไป (Round Robin)
            m_currentPot++;
            if (m_currentPot > 3) m_currentPot = 1;

            PotConfig cfg = m_manager.getPotConfig(m_currentPot);
            
            // 1. เช็ค Active
            if (!cfg.isActive) return; 

            // 2. เช็ค Safety Cut (ถ้ากระถางนี้ Error ครบ 5 ครั้งแล้ว ให้ข้ามไปเลย ไม่ต้องตรวจ)
            if (m_potRetryCounts[m_currentPot - 1] >= 5) {
                // (Optional) อาจจะปริ้นบอกนานๆที ว่า Pot นี้โดนตัด
                return; 
            }

            // 3. เช็คเวลา
            bool inPhTime = isTimeInRange(cfg.ph_t1_start, cfg.ph_t1_end, currentMins) ||
                            isTimeInRange(cfg.ph_t2_start, cfg.ph_t2_end, currentMins);
            
            bool inEcTime = isTimeInRange(cfg.ec_t1_start, cfg.ec_t1_end, currentMins) ||
                            isTimeInRange(cfg.ec_t2_start, cfg.ec_t2_end, currentMins);

            if (inPhTime || inEcTime) {
                m_nutState = SAMPLING_START;
            }
            break;
        }

        case SAMPLING_START:
            Serial.printf("[Auto] Pot %d: Sampling Start (Retry: %d)\n", m_currentPot, m_potRetryCounts[m_currentPot-1]);
            m_manager.controlSampleSolenoid(m_currentPot, true);
            m_timer = currentMillis;
            m_nutState = SAMPLING_WAIT;
            break;

        case SAMPLING_WAIT:
            if (currentMillis - m_timer > 60000) { // รอ 60 วิ (รอแก้วพีทาโกรัสทำงาน + Sensor นิ่ง)
                m_nutState = MEASURING;
            }
            break;

        case MEASURING: {
            float ph = m_manager.getPH();
            float ec = m_manager.getTDS(25.0);
            
            // ปิดวาล์วน้ำตรวจทันที
            m_manager.controlSampleSolenoid(m_currentPot, false); 

            // *** 1. Safety Sensor Check ***
            // ถ้าค่าเป็น 0 (สายหลุด) หรือค่าหลุดโลก -> ห้ามเติม
            bool isSensorError = (ph <= 0.1 || ph > 14.0 || ec <= 0.0 || ec > 10.0);
            
            if (isSensorError) {
                Serial.printf("[Auto] Safety Sensor Triggered! Pot %d Values invalid (pH:%.1f EC:%.1f)\n", m_currentPot, ph, ec);
                m_nutState = NUT_IDLE; // ข้ามไปเลย ไม่เติม
                break;
            }

            PotConfig cfg = m_manager.getPotConfig(m_currentPot);
            
            bool inPhTime = isTimeInRange(cfg.ph_t1_start, cfg.ph_t1_end, currentMins) ||
                            isTimeInRange(cfg.ph_t2_start, cfg.ph_t2_end, currentMins);
            bool inEcTime = isTimeInRange(cfg.ec_t1_start, cfg.ec_t1_end, currentMins) ||
                            isTimeInRange(cfg.ec_t2_start, cfg.ec_t2_end, currentMins);

            m_needAcid = (ph > cfg.phMax) && inPhTime;
            m_needBase = (ph < cfg.phMin) && inPhTime;
            m_needFertA = (ec < cfg.ecMin) && inEcTime;
            m_needFertB = (ec < cfg.ecMin) && inEcTime;

            if (m_needAcid || m_needBase || m_needFertA || m_needFertB) {
                // ต้องการเติม -> เช็ค Safety Cut
                if (m_potRetryCounts[m_currentPot - 1] < 5) {
                    // ยังไม่ครบโควต้า 5 ครั้ง -> ลุย!
                    m_potRetryCounts[m_currentPot - 1]++; // บวกเพิ่ม 1 ครั้ง
                    m_nutState = DOSING_START;
                    Serial.printf("[Auto] Pot %d Needs Dosing. Count %d/5\n", m_currentPot, m_potRetryCounts[m_currentPot - 1]);
                } else {
                    // ครบ 5 ครั้งแล้วยังไม่หาย -> ตัดระบบ!
                    Serial.printf("[Auto] SAFETY CUT! Pot %d Failed 5 times. Check Tank!\n", m_currentPot);
                    m_nutState = NUT_IDLE;
                }
            } else {
                // ค่าปกติ (Target Reached) -> รีเซ็ตตัวนับ Safety Cut เป็น 0
                if (m_potRetryCounts[m_currentPot - 1] > 0) {
                    Serial.printf("[Auto] Pot %d Target Reached! Safety Counter Reset.\n", m_currentPot);
                    m_potRetryCounts[m_currentPot - 1] = 0; 
                }
                m_nutState = NUT_IDLE; 
            }
            break;
        }

        case DOSING_START:
            m_manager.controlFillSolenoid(m_currentPot, true);
            m_timer = currentMillis;
            m_nutState = DOSING_PUMP_ON;
            break;

        case DOSING_PUMP_ON:
            if (currentMillis - m_timer > 2000) {
                if (m_needAcid) m_manager.controlPumpAcid(true);
                if (m_needBase) m_manager.controlPumpBase(true);
                if (m_needFertA) m_manager.controlPumpA(true);
                if (m_needFertB) m_manager.controlPumpB(true);
                
                m_timer = currentMillis;
                m_nutState = DOSING_PUMP_OFF;
            }
            break;

        case DOSING_PUMP_OFF:
            if (currentMillis - m_timer > 10000) { // ปั๊ม 10 วิ
                m_manager.controlPumpAcid(false);
                m_manager.controlPumpBase(false);
                m_manager.controlPumpA(false);
                m_manager.controlPumpB(false);
                
                m_timer = currentMillis;
                m_nutState = DOSING_FINISH;
            }
            break;

        case DOSING_FINISH:
            if (currentMillis - m_timer > 2000) {
                m_manager.controlFillSolenoid(m_currentPot, false);
                
                // จบงาน -> กลับไป IDLE (เดี๋ยวมันจะวนไป m_currentPot++ เอง เพื่อไปกระถางถัดไป)
                m_nutState = NUT_IDLE;
                Serial.println("[Auto] Dosing Done. Moving Next.");
            }
            break;
    }
}

// Helper: Time Check
bool AutoController::isTimeInRange(int start, int end, int current) {
    if (start == end) return false; // ตั้งเวลาเท่ากัน = ปิด
    if (start < end) {
        return (current >= start && current < end);
    } else {
        return (current >= start || current < end); // ข้ามคืน
    }
}

float AutoController::getCurrentTemp() {
    // return m_dht.getTemperature(); // หรือ
    return m_dht.getTemperature();
}

float AutoController::getCurrentHumid() {
    // return m_dht.getHumidity(); // หรือ
    return m_dht.getHumidity();
} 