#ifndef DATETIME_MENU_H
#define DATETIME_MENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "../core/DeviceManager.h"

class DateTimeMenu {
public:
    DateTimeMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr);

    void begin();              // เรียกเมื่อเริ่มเข้าหน้านี้
    bool handleKey(char key);  // return false ถ้ากดออก (#)
    void update();             // สำหรับ refresh เวลา (ให้วินาทีเดิน)

private:
    LiquidCrystal_I2C& m_lcd;
    DeviceManager& m_deviceManager;

    void draw();
    void loadCurrentTime();    // ดึงเวลาจริงมาใส่ตัวแปร temp

    // ตัวแปรสำหรับ Edit Mode
    int dtCursor = 0;          // 0=Year, 1=Month, 2=Day, 3=Hour, 4=Min
    int tempY, tempM, tempD, tempH, tempMin; 
    bool isEditingTime = false;
    
    unsigned long lastRefresh = 0;
};

#endif