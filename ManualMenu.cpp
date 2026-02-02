#include "ManualMenu.h"

ManualMenu::ManualMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, SystemState& state)
    : m_lcd(lcd), m_deviceManager(deviceMgr), m_state(state)
{
}

void ManualMenu::begin() {
    manualCursor = 0;
    draw();
}

void ManualMenu::update() {
    // Refresh หน้าจอทุก 1 วินาที เพื่อ update สถานะ (เช่น ON/OFF)
    if (millis() - lastRefresh > 1000) {
        draw();
        lastRefresh = millis();
    }
}

void ManualMenu::draw() {
    m_lcd.clear();
    int startLine = 0;
    if (manualCursor > 3) startLine = manualCursor - 3;
    if (startLine > TOTAL_ITEMS - 4) startLine = TOTAL_ITEMS - 4;
    if (startLine < 0) startLine = 0;

    for (int i = 0; i < 4; i++) {
        int itemIdx = startLine + i;
        if (itemIdx >= TOTAL_ITEMS) break;

        m_lcd.setCursor(0, i);
        if (itemIdx == manualCursor) m_lcd.print("> "); else m_lcd.print("  ");

        if (itemIdx == 0) {
            m_lcd.print("Master: ");
            m_lcd.print(m_state.isManualMode ? "ON" : "OFF");
        }
        else if (itemIdx <= TOTAL_RELAY) {
            int rIdx = itemIdx - 1; 
            m_lcd.print(relayNames[rIdx]); m_lcd.print(": ");
            bool isOn = m_deviceManager.getRelayState(rIdx);
            m_lcd.print(isOn ? "RUN" : "STOP");
        }
        else if (itemIdx <= TOTAL_RELAY + TOTAL_PWM) {
            int pIdx = itemIdx - (TOTAL_RELAY + 1); 
            m_lcd.print(pwmNames[pIdx]); m_lcd.print(":");
            bool isOn = false; int percent = 0;
            if (pIdx == 0) { isOn = m_deviceManager.getPumpState(); percent = m_deviceManager.getPumpPercent(); }
            else if (pIdx == 1) { isOn = m_deviceManager.getHeaterState(1); percent = m_deviceManager.getHeaterPercent(1); }
            else if (pIdx == 2) { isOn = m_deviceManager.getHeaterState(2); percent = m_deviceManager.getHeaterPercent(2); }
            else if (pIdx == 3) { isOn = m_deviceManager.getFanState(); percent = m_deviceManager.getFanPercent(); }
            m_lcd.print(isOn ? "RUN" : "STOP"); m_lcd.print(" "); m_lcd.print(percent); m_lcd.print("%");
        }
        else {
            m_lcd.print("Exit");
        }
    }
}

bool ManualMenu::handleKey(char key) {
    bool needUpdate = false;

    // Navigation
    if (key == '2') { manualCursor--; if (manualCursor < 0) manualCursor = TOTAL_ITEMS - 1; needUpdate = true; }
    else if (key == '8') { manualCursor++; if (manualCursor >= TOTAL_ITEMS) manualCursor = 0; needUpdate = true; }
    
    // Action (Enter / Toggle)
    else if (key == 'A') {
        if (manualCursor == 0) { // Toggle Master
            m_state.isManualMode = !m_state.isManualMode;
            
            // *** เพิ่ม: ถ้าปิด Manual ให้ Reset อุปกรณ์ทุกตัวทันที ***
            if (!m_state.isManualMode) {
                resetAllDevices();
            }
            needUpdate = true; 
        }
        else if (manualCursor == TOTAL_ITEMS - 1) { // Exit Menu
            return false; // แจ้ง DisplayMenu ว่าให้ออก
        }
        else if (m_state.isManualMode) { // Toggle Device
            needUpdate = true;
            if (manualCursor <= TOTAL_RELAY) {
                int rIdx = manualCursor - 1;
                bool currentState = m_deviceManager.getRelayState(rIdx);
                m_deviceManager.setRelay(rIdx, !currentState); 
            }
            else if (manualCursor <= TOTAL_RELAY + TOTAL_PWM) {
                int pIdx = manualCursor - (TOTAL_RELAY + 1);
                if (pIdx == 0) { bool current = m_deviceManager.getPumpState(); m_deviceManager.setPump(m_deviceManager.getPumpPercent(), !current); }
                else if (pIdx == 1) { bool current = m_deviceManager.getHeaterState(1); m_deviceManager.setHeater(1, m_deviceManager.getHeaterPercent(1), !current); }
                else if (pIdx == 2) { bool current = m_deviceManager.getHeaterState(2); m_deviceManager.setHeater(2, m_deviceManager.getHeaterPercent(2), !current); }
                else if (pIdx == 3) { bool current = m_deviceManager.getFanState(); m_deviceManager.setFan(m_deviceManager.getFanPercent(), !current); }
            }
        }
    }
    // PWM Adjust (4=Dec, 6=Inc)
    else if (m_state.isManualMode && (key == '4' || key == '6')) {
        if (manualCursor > TOTAL_RELAY && manualCursor <= TOTAL_RELAY + TOTAL_PWM) {
            int pIdx = manualCursor - (TOTAL_RELAY + 1);
            // ... Logic ปรับค่า PWM ...
            int currentVal = 0; bool isRunning = false;
            if (pIdx == 0) { currentVal = m_deviceManager.getPumpPercent(); isRunning = m_deviceManager.getPumpState(); } 
            else if (pIdx == 1) { currentVal = m_deviceManager.getHeaterPercent(1); isRunning = m_deviceManager.getHeaterState(1); }
            else if (pIdx == 2) { currentVal = m_deviceManager.getHeaterPercent(2); isRunning = m_deviceManager.getHeaterState(2); }
            else if (pIdx == 3) { currentVal = m_deviceManager.getFanPercent(); isRunning = m_deviceManager.getFanState(); }

            if (isRunning) {
                if (key == '4') currentVal -= 5; if (key == '6') currentVal += 5; 
                if (currentVal < 0) currentVal = 0; if (currentVal > 100) currentVal = 100;
                
                if (pIdx == 0) m_deviceManager.setPump(currentVal, true);
                else if (pIdx == 1) m_deviceManager.setHeater(1, currentVal, true);
                else if (pIdx == 2) m_deviceManager.setHeater(2, currentVal, true);
                else if (pIdx == 3) m_deviceManager.setFan(currentVal, true);
                needUpdate = true;
            }
        }
    }

    if (needUpdate) draw();
    return true; // ยังอยู่ในหน้านี้
}

void ManualMenu::resetAllDevices() {
    for (int i = 0; i < 16; i++) { m_deviceManager.setRelay(i, false); }
    m_deviceManager.setPump(0, false); m_deviceManager.setFan(0, false);
    m_deviceManager.setHeater(1, 0, false); m_deviceManager.setHeater(2, 0, false);
}