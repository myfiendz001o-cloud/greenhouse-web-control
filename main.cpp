#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad_I2C.h>

// Config & Core
#include "config/Definitions.h"
#include "core/SystemState.h"
#include "core/DeviceManager.h"
#include "core/AutoController.h"

// Network & UI
#include "ui/WiFiMenu.h"
#include "network/FirebaseManager.h" 
#include "ui/DisplayMenu.h"

// --- 1. Hardware Objects ---
LiquidCrystal_I2C lcd(LCD_ADDR, 20, 4);

// Keypad Setup
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {7, 6, 5, 4};
byte colPins[COLS] = {3, 2, 1, 0};

Keypad_I2C myKeypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS, KEYPAD_ADDR, PCF8574);

// --- 2. System Objects ---
SystemState sysState;
DeviceManager deviceManager; 
WiFiMenu wifiMenu(lcd, myKeypad);

// AutoController สร้างก่อน DisplayMenu
AutoController autoController(deviceManager, sysState);

// ส่งทุกอย่างเข้า DisplayMenu
DisplayMenu displayMenu(lcd, myKeypad, sysState, wifiMenu, deviceManager, autoController); 

void setup() {
    esp_log_level_set("gpio", ESP_LOG_NONE);
    Serial.begin(115200);
    Wire.begin(I2C_SDA, I2C_SCL); 
    myKeypad.begin(makeKeymap(keys));
    
    lcd.init();
    lcd.backlight();
    
    Serial.println("System Booting...");
    deviceManager.begin();
    
    // -----------------------------------------------------------
    // จุดเชื่อมต่อ WiFi และ Firebase
    // -----------------------------------------------------------
    if (wifiMenu.tryAutoConnect()) {
        sysState.isWifiConnected = true;
        Serial.println("WiFi Connected! Initializing Firebase...");
        
        // Setup Firebase
        setupFirebase(); 
        
    } else {
        sysState.isWifiConnected = false;
        Serial.println("WiFi Failed or Skipped. Running Offline Mode.");
    }
    // -----------------------------------------------------------
    
    displayMenu.begin();
}

void loop() {
    // 1. รับค่าปุ่มกด
    char key = myKeypad.getKey();
    
    // 2. อัปเดตหน้าจอ (ส่ง key เข้าไป)
    // หน้าจอ Manual จะอ่านค่า sysState.isManualMode และ DeviceManager ไปโชว์เอง
    displayMenu.update(key);
    
    // 3. จัดการ Firebase (Sync Web <-> System)
    // ทำงานทุก 1 วินาที (เพื่อให้กดปุ่มบนเว็บแล้วตอบสนองเร็วพอควร)
    static unsigned long lastFirebaseRun = 0;
    
    // เพิ่มตัวแปรเช็คว่า Web สั่ง Manual หรือไม่
    bool webManualActive = false; 

    if (sysState.isWifiConnected && millis() - lastFirebaseRun > 1000) {
        if (isFirebaseReady()) {
            
            // [SYNC 1: รับคำสั่งจากเว็บ]
            // ฟังก์ชันนี้จะไปคุม Hardware ให้เอง และคืนค่า true ถ้า Web สั่ง Manual ON
            webManualActive = processManualControl(deviceManager);

            // [SYNC 2: อัปเดตสถานะให้ตรงกัน]
            // ถ้า Web สั่ง Manual -> บังคับให้หน้าจอเข้าโหมด Manual ด้วย
            // (ทำให้บรรทัด "Master: ON" บนจอ LCD เปลี่ยนตามเว็บ)
            if (webManualActive) {
                sysState.isManualMode = true;
            } 
            // หมายเหตุ: ถ้า Web เป็น OFF เราปล่อยให้ sysState เป็นค่าเดิม 
            // เผื่อกรณี User เดินมากดเปิด Manual ที่หน้าตู้เองตอนเน็ตหลุด

            // [SYNC 3: ส่งค่า Sensor กลับไปโชว์บนเว็บ]
            FirebaseJson json;
            json.set("Sensors/Water/pH", deviceManager.getPH());
            json.set("Sensors/Water/EC", deviceManager.getTDS(25.0)); 
            json.set("Sensors/Room1/Temp", autoController.getCurrentTemp());
            json.set("Sensors/Room1/Humidity", autoController.getCurrentHumid());    
            json.set("Sensors/Room1/Light", deviceManager.getLux());
            
            // ส่งขึ้น path root หรือ path ที่ต้องการ
            Firebase.RTDB.updateNode(&fbdo_general, "/", &json);

            // Serial.print("."); // Debug
        }
        lastFirebaseRun = millis();
    }

    // 4. รันระบบ Auto (มีเงื่อนไขป้องกันการตีกัน)
    static unsigned long lastAutoRun = 0;
    if (millis() - lastAutoRun > 500) {
        
        // *** สำคัญมาก: ถ้า Manual ทำงานอยู่ ห้าม Auto ยุ่ง ***
        if (sysState.isManualMode) {
             // Manual Mode Active: Auto Controller Paused
        } else {
             // Auto Mode Active
             autoController.run();
        }
        
        lastAutoRun = millis();
    }
}