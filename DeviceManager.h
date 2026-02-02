#ifndef DEVICE_MANAGER_H
#define DEVICE_MANAGER_H

#include <Arduino.h>
#include <ArduinoModbus.h>
#include "config/Definitions.h"
#include <ArduinoModbus.h>
#include "RTClib.h"
#include <Wire.h>     
#include <BH1750.h>     




// โครงสร้างข้อมูล Device (จากโค้ดเก่า)
struct DeviceControl {
  const char *name; // เปลี่ยนจาก firebasePath เป็น name ให้เข้าใจง่าย
  byte slaveID;
  int relayAddress;
  int lastState;
};


// โครงสร้างข้อมูลกระถาง (เพิ่มเรื่องเวลาเข้าไป)
struct PotConfig {
    bool isActive;     // *** เพิ่ม: สถานะว่าปลูกอยู่หรือไม่
    int currentDay;    // วันที่ปลูกปัจจุบัน
    int harvestDays;   // เป้าหมายวันเก็บเกี่ยว
    
    float phMin; float phMax;
    float ecMin; float ecMax;
    int lightDuration;

    // Time Ranges (เหมือนเดิม)
    int ph_t1_start; int ph_t1_end;
    int ph_t2_start; int ph_t2_end;
    int ec_t1_start; int ec_t1_end;
    int ec_t2_start; int ec_t2_end;
    int dev_t1_start; int dev_t1_end;
    int dev_t2_start; int dev_t2_end;
};

// 2. Struct สำหรับสภาพแวดล้อม (Global)
struct GlobalConfig {
    bool isSystemRun;
    float tempMin;
    float tempMax;
    float humidMin;
    float humidMax;
    
    // Schedule (เก็บเป็นนาทีตั้งแต่เที่ยงคืน เช่น 08:00 = 480)
    int onTime1;  
    int offTime1;
    int onTime2;
    int offTime2;
    
    // 0=Temp, 1=Humid, 2=Both
    int controlMode; 
};


class DeviceManager {
public:
    void begin();
    
    // *** เพิ่มส่วนจัดการ RTC ***
    void setupRTC();
    DateTime getCurrentTime();
    void setDateTime(int y, int m, int d, int h, int min, int s);

    // ฟังก์ชันสั่งงาน (Manual Control)
    void setRelay(int deviceIndex, bool state);
    void setPump(int percent, bool onOff);
    void setFan(int percent, bool onOff);
    
    // ฟังก์ชัน Helper เพื่อดูสถานะ
    bool getRelayState(int deviceIndex);
    int getPumpPercent() { return m_pumpPercent; }
    bool getPumpState() { return m_pumpOn; }
    int getFanPercent() { return m_fanPercent; }
    bool getFanState() { return m_fanOn; }

    // *** เพิ่ม: Heater ***
    // index: 1=Heater1, 2=Heater2 (เพื่อให้ง่ายต่อการเรียก)
    void setHeater(int index, int percent, bool onOff); 
    bool getHeaterState(int index);
    int getHeaterPercent(int index);

    // จำนวน Device ทั้งหมด (16 ตัวตามโค้ดเก่า)
    static const int DEVICE_COUNT = 19;
    DeviceControl devices[DEVICE_COUNT] = {
        // === Light ===
        {"Light_1", 1, 7, 0}, // Light1
        {"Light_2", 1, 6, 0}, // Light2
        {"Light_3", 1, 8, 0}, // Light3

        // === OX (Air) ===
        {"Air_1", 1, 14, 0}, // OX1
        {"Air_2", 1, 15, 0}, // OX2
        {"Air_3", 1, 16, 0}, // OX3

        // === Pump ===
        {"Pump_Base", 1, 12, 0}, // Pump1 (pH Up)
        {"Pump_A", 1, 9, 0},     // Pump2
        {"Pump_B", 1, 10, 0},    // Pump3
        {"Pump_Acid", 1, 11, 0}, // Pump4 (pH Down)

        // === SOI ===
        {"SOI_Sample_1", 1, 1, 0}, // SOI1 ปล่อย กระถาง 1
        {"SOI_Sample_2", 1, 2, 0},     // SOI2 เติม กระถาง ...
        {"SOI_Sample_3", 1, 3, 0}, // SOI3 ปล่อย กระถาง 3
        {"SOI_Fill_1", 1, 4, 0},       // SOI4 เติม กระถาง ...
        {"SOI_Fill_2", 1, 5, 0},   // SOI5 ปล่อย กระถาง 2
        {"SOI_Fill_3", 1, 13, 0},      // SOI6 เติม กระถาง ...

        {"Fan_Heater_1", 2, 9, 0}, // [16] Board 2, R9
        {"Fan_Heater_2", 2, 10, 0}, // [17] Board 2, R10
        {"Pump_SOI_Sample", 2, 11, 0} // [18] Board 2, R10
    };
     
    void controlSampleSolenoid(int potIndex, bool state) {
        if(potIndex == 1) setRelay(0, state); // R1
        if(potIndex == 2) setRelay(1, state); // R2
        if(potIndex == 3) setRelay(2, state); // R3
    }

    void controlFillSolenoid(int potIndex, bool state) {
        if(potIndex == 1) setRelay(3, state); // R4
        if(potIndex == 2) setRelay(4, state); // R5
        if(potIndex == 3) setRelay(12, state); // R13
    }

    void controlLight(int potIndex, bool state) {
        if(potIndex == 1) setRelay(6, state); // R7
        if(potIndex == 2) setRelay(5, state); // R6
        if(potIndex == 3) setRelay(7, state); // R8
    }
    
    void controlAirPump(int potIndex, bool state) {
        if(potIndex == 1) setRelay(13, state); // R14
        if(potIndex == 2) setRelay(14, state); // R15
        if(potIndex == 3) setRelay(15, state); // R16
    }

    // ปั๊มสาร (Relay)
    void controlPumpAcid(bool state) { setRelay(11, state); } // R12 (Index 11)
    void controlPumpBase(bool state) { setRelay(8, state); }  // R9  (Index 8)
    void controlPumpA(bool state)    { setRelay(9, state); }  // R10 (Index 9)
    void controlPumpB(bool state)    { setRelay(10, state); } // R11 (Index 10)
    
    // ...
    // *** ส่วนจัดการ Settings ***
    PotConfig getPotConfig(int potIndex); // index 1-3
    void setPotConfig(int potIndex, PotConfig config);
    
    void cancelPlanting(int potIndex);
    
    GlobalConfig getGlobalConfig();
    void setGlobalConfig(GlobalConfig config);
    
    // Helper แปลงนาทีเป็น HH:MM string
    String minutesToTime(int minutes);
    // *** เพิ่ม: Sensor Reading Functions ***
    float getPH();              // อ่านค่า pH
    float getTDS(float temperature = 25.0); // อ่านค่า TDS (รับอุณหภูมิไปชดเชยได้)
    float getLux();
    float getTemp(); 
    float getHumid();

private:
    // ตัวแปรสถานะภายใน
    bool isAnySOIActive();
    int m_pumpPercent = 0;
    bool m_pumpOn = false;
    int m_fanPercent = 0;
    bool m_fanOn = false;
    
    // *** เพิ่ม: Heater Vars (เก็บค่าเพื่อโชว์หน้าจอ) ***
    int m_heater1Percent = 0;
    bool m_heater1On = false;
    int m_heater2Percent = 0;
    bool m_heater2On = false;

    // ฟังก์ชัน update PWM ภายใน (copy logic เก่ามา)
    void updatePumpPWM();
    void updateFanPWM();
    void updateHeaterHardware(int index);
    
    // Data Store
    PotConfig m_pots[3]; // เก็บ Pot 1,2,3
    GlobalConfig m_global;

    void initDefaultSettings(); // ค่าเริ่มต้น
    RTC_DS3231 rtc;
    BH1750 lightMeter; // เพิ่ม: Object วัดแสง

    // Helper สำหรับ TDS (Median Filter)
    int getMedianNum(int bArray[], int iFilterLen);
    
};

#endif