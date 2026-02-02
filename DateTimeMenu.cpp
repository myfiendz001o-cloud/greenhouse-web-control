#include "DateTimeMenu.h"

DateTimeMenu::DateTimeMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr)
    : m_lcd(lcd), m_deviceManager(deviceMgr)
{
}

void DateTimeMenu::begin() {
    isEditingTime = false;
    loadCurrentTime();
    draw();
}

void DateTimeMenu::update() {
    // ถ้าไม่ได้กำลังแก้ ให้ refresh เวลาจริงทุก 1 วินาที
    if (!isEditingTime && millis() - lastRefresh > 1000) {
        loadCurrentTime();
        draw();
        lastRefresh = millis();
    }
}

void DateTimeMenu::loadCurrentTime() {
    DateTime now = m_deviceManager.getCurrentTime();
    tempY = now.year();
    tempM = now.month();
    tempD = now.day();
    tempH = now.hour();
    tempMin = now.minute();
}

void DateTimeMenu::draw() {
    m_lcd.clear();
    
    // Header
    m_lcd.setCursor(0, 0);
    if (isEditingTime) m_lcd.print("EDIT MODE  [Save:A]");
    else m_lcd.print("DATE/TIME  [Edit:A]");

    // Helper function (lambda)
    auto printTwo = [&](int val) { if(val<10) m_lcd.print("0"); m_lcd.print(val); };

    // --- Date: YYYY/MM/DD ---
    m_lcd.setCursor(0, 1);
    m_lcd.print("Date: ");
    
    // Year
    if(isEditingTime && dtCursor == 0) m_lcd.print(">"); 
    m_lcd.print(tempY);
    if(isEditingTime && dtCursor == 0) m_lcd.print("<");
    else m_lcd.print("/");

    // Month
    if(isEditingTime && dtCursor == 1) m_lcd.print(">");
    printTwo(tempM);
    if(isEditingTime && dtCursor == 1) m_lcd.print("<");
    else m_lcd.print("/");

    // Day
    if(isEditingTime && dtCursor == 2) m_lcd.print(">");
    printTwo(tempD);
    if(isEditingTime && dtCursor == 2) m_lcd.print("<");

    // --- Time: HH:MM ---
    m_lcd.setCursor(0, 2);
    m_lcd.print("Time: ");

    // Hour
    if(isEditingTime && dtCursor == 3) m_lcd.print(">");
    printTwo(tempH);
    if(isEditingTime && dtCursor == 3) m_lcd.print("<");
    else m_lcd.print(":");

    // Minute
    if(isEditingTime && dtCursor == 4) m_lcd.print(">");
    printTwo(tempMin);
    if(isEditingTime && dtCursor == 4) m_lcd.print("<");
    
    // Footer
    m_lcd.setCursor(0, 3);
    m_lcd.print("# to Back");
}

bool DateTimeMenu::handleKey(char key) {
    if (key == '#') {
        if (isEditingTime) {
            isEditingTime = false; // ยกเลิกการแก้
            loadCurrentTime();     // โหลดเวลาจริงกลับมาแสดง
            draw();
            return true; // ยังอยู่ในหน้านี้
        } else {
            return false; // ออกไปหน้า Main
        }
    }

    if (key == 'A') {
        if (!isEditingTime) {
            isEditingTime = true; // เริ่มแก้ไข
            dtCursor = 0;         // เริ่มที่ปี
        } else {
            // บันทึกค่าลง RTC
            m_deviceManager.setDateTime(tempY, tempM, tempD, tempH, tempMin, 0);
            isEditingTime = false;
        }
        draw();
        return true;
    }

    // Logic การเลื่อน Cursor และปรับค่า
    if (isEditingTime) {
        if (key == '2') { // เลื่อนซ้าย/ขึ้น
            dtCursor--; 
            if (dtCursor < 0) dtCursor = 4;
            draw();
        }
        if (key == '8') { // เลื่อนขวา/ลง
            dtCursor++; 
            if (dtCursor > 4) dtCursor = 0;
            draw();
        }

        if (key == '4' || key == '6') { // ลบ หรือ บวก ค่า
            int change = (key == '6') ? 1 : -1;

            if (dtCursor == 0) { tempY += change; } // Year
            else if (dtCursor == 1) { 
                tempM += change; 
                if(tempM < 1) tempM = 12; if(tempM > 12) tempM = 1; 
            }
            else if (dtCursor == 2) { 
                tempD += change; 
                if(tempD < 1) tempD = 31; if(tempD > 31) tempD = 1; 
            }
            else if (dtCursor == 3) { 
                tempH += change; 
                if(tempH < 0) tempH = 23; if(tempH > 23) tempH = 0; 
            }
            else if (dtCursor == 4) { 
                tempMin += change; 
                if(tempMin < 0) tempMin = 59; if(tempMin > 59) tempMin = 0; 
            }
            draw();
        }
    }
    return true;
}