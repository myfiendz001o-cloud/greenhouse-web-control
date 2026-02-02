#ifndef AUTO_CONTROLLER_H
#define AUTO_CONTROLLER_H

#include <Arduino.h>
#include "DeviceManager.h"
#include "SystemState.h"
#include "config/Definitions.h"
#include "DHT22.h"

enum NutrientsState {
    NUT_IDLE,           // ว่าง
    SAMPLING_START, // เริ่มเปิดน้ำตรวจ
    SAMPLING_WAIT,  // รอน้ำไหล 1 นาที
    MEASURING,      // อ่านค่า Sensor
    DOSING_START,   // เริ่มเติมปุ๋ย (เปิด Solenoid)
    DOSING_PUMP_ON, // เปิดปั๊ม
    DOSING_PUMP_OFF,// ปิดปั๊ม (รอ Solenoid ปิด)
    DOSING_FINISH   // จบกระบวนการ
};

class AutoController {
public:
    AutoController(DeviceManager& manager, SystemState& state);
    float getCurrentTemp();
    float getCurrentHumid();
    void run();

private:
    DeviceManager& m_manager;
    SystemState& m_state;
    DHT22 m_dht; 

    // --- Core Process ---
    void checkSensors();       
    void processEnvironment(); // คุม Temp/Humid
    void processSchedule();    // Master Timer (T1/T2 Global)
    void processPotLights();   // *** คุมไฟแยกกระถาง (Lux + Duration + DeviceTime)
    void processNutrients();   // *** คุมปุ๋ย (pH/EC + Dosing Schedule)

    // --- Helpers ---
    bool isTimeInRange(int startMins, int endMins, int currentMins);

    // --- Nutrients Vars ---
    NutrientsState m_nutState = NUT_IDLE;
    unsigned long m_timer = 0;
    int m_currentPot = 1; 
    bool m_needAcid = false;
    bool m_needBase = false;
    bool m_needFertA = false;
    bool m_needFertB = false;

    // --- Light Vars (สำหรับนับชั่วโมงแสง) ---
    float m_accumulatedLightMins[3] = {0, 0, 0}; // เก็บนาทีแสงสะสมของ 3 กระถาง
    int m_lastDay = -1;                          // เอาไว้เช็คขึ้นวันใหม่เพื่อรีเซ็ตค่า
    unsigned long m_lastLightCheck = 0;          // เอาไว้นับ Delta Time

    // *** เพิ่มตัวแปรนี้: เก็บจำนวนครั้งที่เติมไม่สำเร็จ แยกรายกระถาง [0]=Pot1, [1]=Pot2, [2]=Pot3 ***
    int m_potRetryCounts[3] = {0, 0, 0};
};

#endif