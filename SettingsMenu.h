#ifndef SETTINGS_MENU_H
#define SETTINGS_MENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "core/DeviceManager.h"
#include "core/SystemState.h" 

// ย้าย Enum มาไว้ที่นี่
enum SettingState {
    SET_MAIN,       // เมนูหลักของการตั้งค่า
    SET_POT_EDIT,   // กำลังแก้ค่าใน Pot
    SET_ENV_EDIT,   // กำลังแก้ค่า Temp/Humid
    SET_SCHED_EDIT, // กำลังแก้เวลา
    SET_MODE_EDIT   // กำลังแก้โหมด
};

class SettingsMenu {
public:
    // Constructor รับ LCD และ DeviceManager
    SettingsMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, SystemState& state);

    void begin(); // เรียกเมื่อเข้าหน้านี้ครั้งแรก (รีเซ็ต cursor)
    bool handleKey(char key); // return false ถ้ากดออก (Back จากหน้าแรก)
    void draw(); // วาดหน้าปัจจุบันตาม State

private:
    LiquidCrystal_I2C& m_lcd;
    DeviceManager& m_deviceManager;
    SystemState& m_state;

    // ตัวแปร State ภายใน
    SettingState settingState = SET_MAIN;
    int settingCursor = 0;
    int selectedPot = 1;
    int isEditingValue = 0; // 0=No, 1=Start/Value, 2=End (Time)

    // Helper functions (ย้ายมาจาก DisplayMenu)
    void drawSettingsMain();
    void drawPotSettings();
    void drawEnvSettings();
    void drawScheduleSettings();
    void drawModeSettings();
    
    // ฟังก์ชันช่วย Reset อุปกรณ์ (เมื่อปิด Auto)
    void resetDevices();
};

#endif