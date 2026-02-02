// src/config/Definitions.h
#ifndef DEFINITIONS_H
#define DEFINITIONS_H
#include <Arduino.h>

#define DHT_PIN 32 
#define TDS_PIN 34   
#define PH_PIN 35


// --- 5. I2C (LCD) ---
#define I2C_SDA 21
#define I2C_SCL 22

#define LCD_ADDR 0x27     
#define KEYPAD_ADDR 0x21 //keypad I2C address
#define BH1750_ADDR 0x23

// Pump Settings
#define PUMP_PIN 18
#define PUMP_PWM_CHANNEL 0
#define PUMP_PWM_FREQ 5000
#define PUMP_PWM_RES 8

// Fan Settings
#define FAN_PIN 19
#define FAN_PWM_CHANNEL 1
#define FAN_PWM_FREQ 5000  // ใช้ความถี่เท่าปั๊มไหม? ในโค้ดเก่าไม่ได้แยก define แต่ใช้ตัวแปร PWM_FREQ เดียวกัน
#define FAN_PWM_RES 10

// --- HEATER & ZERO CROSS SETTINGS ---
#define HEATER1_PIN 26
#define ZCD1_PIN    27   // ขา Zero Cross

#define HEATER2_PIN 25
#define ZCD2_PIN    33  

// --- System Settings ---
#define WIFI_SSID "YourWifiName"
#define WIFI_PASS "YourWifiPass"
#define FIREBASE_URL "https://your-project.firebaseio.com/"
#define FIREBASE_KEY "your_api_key"

#endif