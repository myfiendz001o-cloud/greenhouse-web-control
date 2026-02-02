#ifndef DISPLAY_MENU_H
#define DISPLAY_MENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad_I2C.h>
#include "core/SystemState.h"
#include "ui/WiFiMenu.h"
#include "ui/SettingsMenu.h"
#include "ui/StatusMenu.h"
#include "ui/ManualMenu.h"
#include "ui/DateTimeMenu.h"
#include "core/DeviceManager.h"
#include "core/AutoController.h"

class DisplayMenu
{
public:
    DisplayMenu(LiquidCrystal_I2C &lcd, Keypad_I2C &keypad, SystemState &state, WiFiMenu &wifiMenu, DeviceManager &deviceMgr, AutoController &autoCtrl);
    void begin();
    void update(char key);

    // void handleMainPage(char key);

private:
    LiquidCrystal_I2C &m_lcd;
    Keypad_I2C &m_keypad;
    SystemState &m_state;
    WiFiMenu &m_wifiMenu;
    StatusMenu m_statusMenu;
    DeviceManager &m_deviceManager;
    AutoController &m_autoCtrl;
    SettingsMenu m_settingsMenu;
    ManualMenu m_manualMenu;
    DateTimeMenu m_dateTimeMenu;

    int dtCursor = 0;                        // 0=Year, 1=Month, 2=Day, 3=Hour, 4=Min
    int tempY, tempM, tempD, tempH, tempMin; // ตัวแปรฝากค่าตอนกดแก้
    bool isEditingTime = false;
    
    // --- ส่วนของ Main Menu ที่ย้ายเข้ามา ---
    void drawMainMenu();
    int mainCursor = 0;
    const char* mainMenuItems[5] = {
        "1. STATUS",
        "2. SETTINGS",
        "3. MANUAL CTRL",
        "4. WIFI CONFIG",
        "5. DATE/TIME"
    };
    
    // สถานะหน้าจอ
    enum Page
    {
        PAGE_MAIN,
        PAGE_STATUS,
        PAGE_SETTINGS,
        PAGE_MANUAL,
        PAGE_WIFI,
        PAGE_DATETIME
    };
    Page currentPage = PAGE_MAIN;


};

#endif