#include "DisplayMenu.h"
#include <Arduino.h>
#include <LiquidCrystal_I2C.h>

DisplayMenu::DisplayMenu(LiquidCrystal_I2C& lcd, Keypad_I2C& keypad, SystemState& state, WiFiMenu& wifiMenu, DeviceManager& deviceMgr, AutoController& autoCtrl)
    : m_lcd(lcd), m_keypad(keypad), m_state(state), m_wifiMenu(wifiMenu),
      m_settingsMenu(lcd, deviceMgr, state),
      m_statusMenu(lcd, deviceMgr, autoCtrl), 
      m_manualMenu(lcd, deviceMgr, state),
      m_dateTimeMenu(lcd, deviceMgr),
      m_deviceManager(deviceMgr), m_autoCtrl(autoCtrl)
{
}

void DisplayMenu::begin() {
    currentPage = PAGE_MAIN;
    mainCursor = 0; 
    drawMainMenu();
}

void DisplayMenu::update(char key) {
    switch (currentPage) {
        case PAGE_MAIN:
            // --- Logic Main Menu อยู่ตรงนี้แล้ว ---
            if (key == '2') { // ขึ้น
                mainCursor--;
                if (mainCursor < 0) mainCursor = 4;
                drawMainMenu();
            }
            else if (key == '8') { // ลง
                mainCursor++;
                if (mainCursor > 4) mainCursor = 0;
                drawMainMenu();
            }
            else if (key == '*' || key == 'A') { // เลือกเมนู
                switch (mainCursor) {
                    case 0: // Status
                        currentPage = PAGE_STATUS;
                        m_statusMenu.begin();
                        break;
                    case 1: // Settings
                        currentPage = PAGE_SETTINGS;
                        m_settingsMenu.begin();
                        break;
                    case 2: // Manual
                        currentPage = PAGE_MANUAL;
                        m_manualMenu.begin();
                        break;
                    case 3: // WiFi
                        m_wifiMenu.handleMainMenu();
                        // WiFi ทำงานเสร็จ กลับมาหน้าหลัก
                        currentPage = PAGE_MAIN;
                        drawMainMenu();
                        break;
                    case 4: // Date/Time
                        currentPage = PAGE_DATETIME;
                        m_dateTimeMenu.begin();
                        break;
                }
            }
            else if (key == '#') {
                drawMainMenu(); // Refresh หน้าจอ
            }
            break;

        case PAGE_MANUAL:
            if (!m_manualMenu.handleKey(key)) {
                currentPage = PAGE_MAIN;
                drawMainMenu();
            } else {
                m_manualMenu.update();
            }
            break;

        case PAGE_STATUS:
            if (!m_statusMenu.handleKey(key)) {
                currentPage = PAGE_MAIN;
                drawMainMenu();
            } else {
                m_statusMenu.update();
            }
            break;

        case PAGE_SETTINGS:
            if (!m_settingsMenu.handleKey(key)) {
                currentPage = PAGE_MAIN;
                drawMainMenu();
            }
            break;

        case PAGE_DATETIME:
            if (!m_dateTimeMenu.handleKey(key)) {
                currentPage = PAGE_MAIN;
                drawMainMenu();
            } else {
                m_dateTimeMenu.update();
            }
            break;

        default:
            currentPage = PAGE_MAIN;
            drawMainMenu();
            break;
    }
}

// ฟังก์ชันวาดเมนูหลัก (ย้ายมาจาก MainMenu.cpp)
void DisplayMenu::drawMainMenu() {
    m_lcd.clear();
    int startIdx = 0;
    if (mainCursor > 3) startIdx = 1; 

    for (int i = 0; i < 4; i++) {
        int itemIdx = startIdx + i;
        if (itemIdx < 5) { 
            m_lcd.setCursor(0, i);
            m_lcd.print(itemIdx == mainCursor ? ">" : " ");
            m_lcd.print(mainMenuItems[itemIdx]);
        }
    }
}