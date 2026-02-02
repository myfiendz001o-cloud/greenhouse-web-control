#ifndef MANUAL_MENU_H
#define MANUAL_MENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "../core/DeviceManager.h"
#include "../core/SystemState.h"

class ManualMenu {
public:
    ManualMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, SystemState& state);
    
    void begin();              // เรียกเมื่อเริ่มเข้าหน้า Manual
    bool handleKey(char key);  // return false ถ้ากดออก
    void update();             // สำหรับ refresh หน้าจออัตโนมัติ

private:
    LiquidCrystal_I2C& m_lcd;
    DeviceManager& m_deviceManager;
    SystemState& m_state;

    void draw();
    void resetAllDevices();

    int manualCursor = 0;
    unsigned long lastRefresh = 0;

    // ค่าคงที่
    static const int TOTAL_RELAY = 16;
    static const int TOTAL_PWM = 4;
    static const int TOTAL_ITEMS = 22; // Master(1) + Relays(16) + PWMs(4) + Exit(1)

    // ชื่ออุปกรณ์
    const char *relayNames[16] = {
        "Light1", "Light2", "Light3", "OX1", "OX2", "OX3",
        "Pump1", "Pump2", "Pump3", "Pump4",
        "SOI1", "SOI2", "SOI3", "SOI4", "SOI5", "SOI6"
    };

    const char *pwmNames[4] = {
        "Evap-Pump",
        "Heater1",
        "Heater2",
        "Vent-Fan"
    };
};

#endif