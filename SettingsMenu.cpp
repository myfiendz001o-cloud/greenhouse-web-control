#include "SettingsMenu.h"

SettingsMenu::SettingsMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, SystemState& state)
    : m_lcd(lcd), m_deviceManager(deviceMgr), m_state(state) 
{
}

void SettingsMenu::begin() {
    settingState = SET_MAIN; 
    settingCursor = 0;
    isEditingValue = 0;
    draw();
}

void SettingsMenu::draw() {
    switch (settingState) {
        case SET_MAIN: drawSettingsMain(); break;
        case SET_POT_EDIT: drawPotSettings(); break;
        case SET_ENV_EDIT: drawEnvSettings(); break;
        case SET_SCHED_EDIT: drawScheduleSettings(); break;
        case SET_MODE_EDIT: drawModeSettings(); break;
    }
}

// Return true = อยู่หน้าเดิม, false = ออกจากหน้า Settings
bool SettingsMenu::handleKey(char key) {
    // 1. ปุ่ม Back (#)
    if (key == '#') {
        if (isEditingValue) {
            isEditingValue = 0; // ออกจากโหมดแก้ค่า
            draw();
        } else {
            // ถ้าย้อนจากหน้าย่อยกลับไปหน้าหลัก Settings
            if (settingState != SET_MAIN) {
                settingState = SET_MAIN; 
                settingCursor = 0;
                draw();
            } else {
                // ถ้าอยู่หน้าหลัก Settings แล้วกด # ให้ return false เพื่อบอก DisplayMenu ว่าจะออก
                return false; 
            }
        }
        return true;
    }

    // ==========================================
    //  STATE: MAIN SETTINGS MENU
    // ==========================================
    if (settingState == SET_MAIN) {
        if (key == '2') { settingCursor--; if(settingCursor < 0) settingCursor = 6; draw(); }
        if (key == '8') { settingCursor++; if(settingCursor > 6) settingCursor = 0; draw(); }
        
        if (key == 'A' || key == '*') { 
            if (settingCursor == 0) {
                // 1. System Toggle (ON/OFF)
                GlobalConfig g = m_deviceManager.getGlobalConfig();
                g.isSystemRun = !g.isSystemRun;

                if (g.isSystemRun) {
                    m_state.isManualMode = false; // ปิด Manual
                    resetDevices(); // Reset อุปกรณ์
                }
                m_deviceManager.setGlobalConfig(g);
                draw();
            } 
            else if (settingCursor >= 1 && settingCursor <= 3) { 
                selectedPot = settingCursor; 
                settingState = SET_POT_EDIT;
                settingCursor = 0; 
                draw();
            } 
            else if (settingCursor == 4) { settingState = SET_ENV_EDIT; settingCursor = 0; draw(); }
            else if (settingCursor == 5) { settingState = SET_SCHED_EDIT; settingCursor = 0; draw(); }
            else if (settingCursor == 6) { settingState = SET_MODE_EDIT; draw(); }
        }
    }

    // ==========================================
    //  STATE: POT EDIT
    // ==========================================
    else if (settingState == SET_POT_EDIT) {
        PotConfig p = m_deviceManager.getPotConfig(selectedPot);
        
        if (isEditingValue == 0) { 
            if (key == '2') { settingCursor--; if(settingCursor < 0) settingCursor = 12; draw(); }
            if (key == '8') { settingCursor++; if(settingCursor > 12) settingCursor = 0; draw(); }
            
            if (key == 'A') { 
                if(settingCursor == 0) { 
                    if(p.isActive) {
                        m_deviceManager.cancelPlanting(selectedPot);
                        draw(); 
                    }
                } else {
                    isEditingValue = 1; 
                    draw(); 
                }
            } 
        } 
        else { 
             if (key == '4' || key == '6') {
                int direction = (key == '6') ? 1 : -1;

                if (settingCursor == 1) {
                    p.harvestDays += direction;
                    if(p.harvestDays < 1) p.harvestDays = 1;
                }
                else if (settingCursor == 2) p.phMin += (direction * 0.1);
                else if (settingCursor == 3) p.phMax += (direction * 0.1);
                else if (settingCursor == 4) p.ecMin += (direction * 0.1);
                else if (settingCursor == 5) p.ecMax += (direction * 0.1);
                else if (settingCursor == 6) {
                    p.lightDuration += direction;
                    if(p.lightDuration < 0) p.lightDuration = 0;
                    if(p.lightDuration > 24) p.lightDuration = 24;
                }
                else if (settingCursor >= 7 && settingCursor <= 12) {
                    int change = direction * 30; 
                    int* targetTime = nullptr;

                    if (settingCursor == 7) targetTime = (isEditingValue == 1) ? &p.ph_t1_start : &p.ph_t1_end;
                    else if (settingCursor == 8) targetTime = (isEditingValue == 1) ? &p.ph_t2_start : &p.ph_t2_end;
                    else if (settingCursor == 9) targetTime = (isEditingValue == 1) ? &p.ec_t1_start : &p.ec_t1_end;
                    else if (settingCursor == 10) targetTime = (isEditingValue == 1) ? &p.ec_t2_start : &p.ec_t2_end;
                    else if (settingCursor == 11) targetTime = (isEditingValue == 1) ? &p.dev_t1_start : &p.dev_t1_end;
                    else if (settingCursor == 12) targetTime = (isEditingValue == 1) ? &p.dev_t2_start : &p.dev_t2_end;

                    if(targetTime != nullptr) {
                        *targetTime += change;
                        if(*targetTime < 0) *targetTime += 1440;
                        if(*targetTime >= 1440) *targetTime -= 1440;
                    }
                }
                m_deviceManager.setPotConfig(selectedPot, p);
                draw();
             }

             if (key == 'A') {
                 if (settingCursor >= 7) {
                     if (isEditingValue == 1) { isEditingValue = 2; draw(); } 
                     else { isEditingValue = 0; draw(); }
                 } else {
                     isEditingValue = 0; draw();
                 }
             }
        }
    }

    // ==========================================
    //  STATE: ENV EDIT
    // ==========================================
    else if (settingState == SET_ENV_EDIT) {
        GlobalConfig g = m_deviceManager.getGlobalConfig();
        if (!isEditingValue) {
             if (key == '2') { settingCursor--; if(settingCursor < 0) settingCursor = 3; draw(); }
             if (key == '8') { settingCursor++; if(settingCursor > 3) settingCursor = 0; draw(); }
             if (key == 'A') { isEditingValue = true; draw(); }
        } else {
             if (key == '4' || key == '6') {
                float change = (key == '6') ? 0.5 : -0.5; 
                if(settingCursor == 0) g.tempMin += change;
                else if(settingCursor == 1) g.tempMax += change;
                else if(settingCursor == 2) g.humidMin += change; 
                else if(settingCursor == 3) g.humidMax += change;
                m_deviceManager.setGlobalConfig(g);
                draw();
             }
             if (key == 'A') { isEditingValue = false; draw(); }
        }
    }

    // ==========================================
    //  STATE: SCHEDULE EDIT
    // ==========================================
    else if (settingState == SET_SCHED_EDIT) {
        GlobalConfig g = m_deviceManager.getGlobalConfig();
        if(!isEditingValue) {
            if (key == '2') { settingCursor--; if(settingCursor < 0) settingCursor = 3; draw(); }
            if (key == '8') { settingCursor++; if(settingCursor > 3) settingCursor = 0; draw(); }
            if (key == 'A') { isEditingValue = true; draw(); }
        } else {
            if (key == '4' || key == '6') {
                int change = (key == '6') ? 30 : -30; 
                if(settingCursor == 0) g.onTime1 += change;
                else if(settingCursor == 1) g.offTime1 += change;
                else if(settingCursor == 2) g.onTime2 += change;
                else if(settingCursor == 3) g.offTime2 += change;
                
                // Wrap time logic
                if(g.onTime1 < 0) g.onTime1 += 1440; if(g.onTime1 >= 1440) g.onTime1 -= 1440;
                if(g.offTime1 < 0) g.offTime1 += 1440; if(g.offTime1 >= 1440) g.offTime1 -= 1440;
                if(g.onTime2 < 0) g.onTime2 += 1440; if(g.onTime2 >= 1440) g.onTime2 -= 1440;
                if(g.offTime2 < 0) g.offTime2 += 1440; if(g.offTime2 >= 1440) g.offTime2 -= 1440;
                
                m_deviceManager.setGlobalConfig(g);
                draw();
            }
             if (key == 'A') { isEditingValue = false; draw(); }
        }
    }

    // ==========================================
    //  STATE: CONTROL MODE EDIT
    // ==========================================
    else if (settingState == SET_MODE_EDIT) {
        GlobalConfig g = m_deviceManager.getGlobalConfig();
        if (key == '4' || key == '6') {
             g.controlMode++;
             if(g.controlMode > 2) g.controlMode = 0;
             m_deviceManager.setGlobalConfig(g);
             draw();
        }
        // กด A ไม่ทำอะไร หรือจะให้กด A เพื่อออกก็ได้
    }

    return true; // ยังอยู่ใน Settings
}

// --------------------------------------------------------
// Draw Functions (เปลี่ยนจาก DisplayMenu:: เป็น SettingsMenu::)
// --------------------------------------------------------

void SettingsMenu::drawSettingsMain() {
    m_lcd.clear();
    GlobalConfig g = m_deviceManager.getGlobalConfig();

    String sysStatus = g.isSystemRun ? "ON " : "OFF";
    String menu0 = "1.System: " + sysStatus;

    const char* items[] = { 
        menu0.c_str(), 
        "2.Pot 1 Setup", 
        "3.Pot 2 Setup", 
        "4.Pot 3 Setup", 
        "5.Environment", 
        "6.Schedule",    
        "7.Control Mode" 
    };
    
    int startIdx = (settingCursor > 3) ? settingCursor - 3 : 0;
    
    for(int i=0; i<4; i++) {
        int idx = startIdx + i;
        if(idx < 7) {
            m_lcd.setCursor(0, i);
            m_lcd.print(idx == settingCursor ? ">" : " ");
            m_lcd.print(items[idx]);
        }
    }
}

void SettingsMenu::drawPotSettings() {
    m_lcd.clear();
    PotConfig p = m_deviceManager.getPotConfig(selectedPot);
    
    m_lcd.setCursor(0,0); m_lcd.print("POT-"); m_lcd.print(selectedPot); 
    
    // แสดงสถานะที่หัวข้อ
    if(p.isActive) {
        m_lcd.print(" Day:"); m_lcd.print(p.currentDay);
    } else {
        m_lcd.print(" [EMPTY]");
    }
    
    // Edit Indicators
    if(isEditingValue == 1) m_lcd.print("*"); // แก้ Start
    else if(isEditingValue == 2) m_lcd.print("#"); // แก้ End

    String menu0 = p.isActive ? "[Cancel Planting]" : "-Edit to Start-";

    const char* labels[] = { 
        menu0.c_str(),      // 0
        "Harvest Day",      // 1
        "pH Min", "pH Max", // 2, 3
        "EC Min", "EC Max", // 4, 5
        "Light Dur",        // 6
        "pH T1", "pH T2",   // 7, 8
        "EC T1", "EC T2",   // 9, 10
        "Dev T1", "Dev T2"  // 11, 12
    };

    // Scroll Logic
    int startIdx = (settingCursor > 2) ? settingCursor - 2 : 0;

    for(int i=0; i<3; i++) {
        int idx = startIdx + i;
        if(idx < 13) {
            m_lcd.setCursor(0, i+1);
            m_lcd.print(idx == settingCursor ? ">" : " ");
            
            if(idx == 0) {
                m_lcd.print(labels[idx]); 
            }
            else if(idx >= 7) { // เวลา
                m_lcd.print(labels[idx]); m_lcd.print(":");
                int tS=0, tE=0;
                if(idx==7) { tS=p.ph_t1_start; tE=p.ph_t1_end; }
                else if(idx==8) { tS=p.ph_t2_start; tE=p.ph_t2_end; }
                else if(idx==9) { tS=p.ec_t1_start; tE=p.ec_t1_end; }
                else if(idx==10) { tS=p.ec_t2_start; tE=p.ec_t2_end; }
                else if(idx==11) { tS=p.dev_t1_start; tE=p.dev_t1_end; }
                else if(idx==12) { tS=p.dev_t2_start; tE=p.dev_t2_end; }
                m_lcd.print(m_deviceManager.minutesToTime(tS)); m_lcd.print("-"); m_lcd.print(m_deviceManager.minutesToTime(tE));
                if(idx == settingCursor) { if(isEditingValue == 1) m_lcd.print("<"); else if(isEditingValue == 2) m_lcd.print(">"); }
            }
            else { // ค่าตัวเลข
                m_lcd.print(labels[idx]); m_lcd.print(":"); 
                float val = 0;
                if(idx==1) val = p.harvestDays;
                else if(idx==2) val = p.phMin;
                else if(idx==3) val = p.phMax;
                else if(idx==4) val = p.ecMin;
                else if(idx==5) val = p.ecMax;
                else if(idx==6) val = p.lightDuration;
                m_lcd.print(val, (idx==1||idx==6)?0:1);
                if(idx == settingCursor && isEditingValue) m_lcd.print("<");
            }
        }
    }
}


void SettingsMenu::drawEnvSettings() {
    m_lcd.clear();
    GlobalConfig g = m_deviceManager.getGlobalConfig();
    
    m_lcd.setCursor(0,0); m_lcd.print("ENV SETUP");
    
    const char* labels[] = { "Temp Min", "Temp Max", "Humid Min", "Humid Max" };
    float values[] = { g.tempMin, g.tempMax, g.humidMin, g.humidMax };
    
    int startIdx = (settingCursor > 2) ? settingCursor - 2 : 0;
    for(int r=0; r<3; r++) {
        int itemIdx = startIdx + r;
        if(itemIdx < 4) {
            m_lcd.setCursor(0, r+1);
            m_lcd.print(itemIdx == settingCursor ? ">" : " ");
            m_lcd.print(labels[itemIdx]); m_lcd.print(": "); m_lcd.print(values[itemIdx], 1);
            if(itemIdx == settingCursor && isEditingValue) m_lcd.print("<");
        }
    }
}

void SettingsMenu::drawScheduleSettings() {
    m_lcd.clear();
    GlobalConfig g = m_deviceManager.getGlobalConfig();
    m_lcd.setCursor(0,0); m_lcd.print("SCHEDULE (Global)");

    const char* labels[] = { "T1 On ", "T1 Off", "T2 On ", "T2 Off" };
    int times[] = { g.onTime1, g.offTime1, g.onTime2, g.offTime2 };

    int startIdx = (settingCursor > 2) ? settingCursor - 2 : 0;
    for(int i=0; i<3; i++) {
        int itemIdx = startIdx + i;
        if (itemIdx < 4) {
             m_lcd.setCursor(0, i+1);
             m_lcd.print(itemIdx == settingCursor ? ">" : " ");
             m_lcd.print(labels[itemIdx]); 
             m_lcd.print(": ");
             m_lcd.print(m_deviceManager.minutesToTime(times[itemIdx]));
             if(itemIdx == settingCursor && isEditingValue) m_lcd.print("<");
        }
    }
}

void SettingsMenu::drawModeSettings() {
    m_lcd.clear();
    GlobalConfig g = m_deviceManager.getGlobalConfig();
    
    m_lcd.setCursor(0,0); m_lcd.print("CONTROL MODE");
    m_lcd.setCursor(0,1); m_lcd.print("Current: ");
    
    if(g.controlMode == 0) m_lcd.print("Temp Only");
    else if(g.controlMode == 1) m_lcd.print("Humid Only");
    else m_lcd.print("Temp & Humid");
    
    m_lcd.setCursor(0, 3);
    m_lcd.print(isEditingValue ? "4/6 to Change" : "4/6 to Select");
}

void SettingsMenu::resetDevices() {
    for (int i = 0; i < 16; i++) { m_deviceManager.setRelay(i, false); }
    m_deviceManager.setPump(0, false); m_deviceManager.setFan(0, false);
    m_deviceManager.setHeater(1, 0, false); m_deviceManager.setHeater(2, 0, false);
}