#ifndef STATUS_MENU_H
#define STATUS_MENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "../core/DeviceManager.h"
#include "../core/AutoController.h"

class StatusMenu {
public:
    StatusMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, AutoController& autoCtrl);
    
    void begin();              // เรียกเมื่อเข้าหน้านี้ครั้งแรก
    bool handleKey(char key);  // จัดการปุ่มกด (return false ถ้ากด # เพื่อออก)
    void update();             // เรียกวนลูปเพื่อรีเฟรชหน้าจอตามเวลา

private:
    LiquidCrystal_I2C& m_lcd;
    DeviceManager& m_deviceManager;
    AutoController& m_autoCtrl;

    int statusCursor = 0;       // 0=Main, 1=Pot1, 2=Pot2, 3=Pot3, 4=Devices
    unsigned long lastRefresh = 0;
    unsigned long lastSensorRead = 0;

    // Cache ตัวแปร
    float cachedPH = 0.0f;
    float cachedEC = 0.0f;

    void updateSensorCache();
    String getLightHourStatus(int potIdx);

    // ฟังก์ชันวาดหน้าย่อย
    void drawStatusDashboard();     // หน้า 0
    void drawStatusPot(int potIdx); // หน้า 1-3
    void drawStatusDevices();       // หน้า 4
};

#endif