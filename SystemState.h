// src/core/SystemState.h
#ifndef SYSTEM_STATE_H
#define SYSTEM_STATE_H

#include <Arduino.h>

struct SystemState {
    // 1. สถานะอุปกรณ์
    bool relayState[16];   // เก็บสถานะ Relay 16 ตัว (True/False)
    int pwmValue[4];       // เก็บค่า PWM 4 ตัว (0-100%)
    int servoAngle[2];     // เก็บมุม Servo 2 ตัว (0-180)

    // 2. ค่า Sensor
    float sensorValues[5]; 

    // 3. โหมดการทำงาน
    bool isAutoMode = true; // True=Auto, False=Manual
    bool isManualMode = false;
    bool isWifiConnected = false;

    // Constructor: กำหนดค่าเริ่มต้น
    SystemState() {
        for(int i=0; i<16; i++) relayState[i] = false;
        for(int i=0; i<4; i++) pwmValue[i] = 0;
        for(int i=0; i<2; i++) servoAngle[i] = 0;
        for(int i=0; i<5; i++) sensorValues[i] = 0.0;
    isManualMode = false;
    }
};

#endif