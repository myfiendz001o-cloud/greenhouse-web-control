// network/FirebaseManager.cpp

#include "FirebaseManager.h"
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// ====== Firebase Config (จากโปรเจ็คเก่า) ======
#define API_KEY       "AIzaSyC2R6F43-hKdOKMBg4Cs3Z5YSztwFrE2bM"
#define DATABASE_URL  "https://test-434fc-default-rtdb.asia-southeast1.firebasedatabase.app"
#define USER_EMAIL    "GCSW_System_Control@gmail.com"
#define USER_PASSWORD "cw63172310"

// สร้าง instance ของตัวแปรที่ประกาศ extern ไว้
FirebaseData fbdo_relay;
FirebaseData fbdo_percent;
FirebaseData fbdo_general;

FirebaseAuth auth;
FirebaseConfig config;

void setupFirebase() {
  Serial.println("--- Setting up Firebase ---");
  
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  // ตั้งค่า Token Callback
  config.token_status_callback = tokenStatusCallback; 
  config.max_token_generation_retry = 5;

  // เริ่มต้น Firebase
  Firebase.begin(&config, &auth);
  
  // สำคัญ: ให้ Firebase พยายามต่อ WiFi ใหม่เองถ้าหลุด 
  // (มันจะใช้ SSID/Pass ที่ WiFiMenu เคย connect ไว้)
  Firebase.reconnectWiFi(true);
  
  Serial.println("Firebase initialized.");
}

bool processManualControl(DeviceManager &manager) {
    if (!Firebase.ready()) return false;

    // 1. เช็คว่าเปิด Manual Mode หรือไม่?
    // ใช้ fbdo_general ประหยัด resource
    if (Firebase.RTDB.getInt(&fbdo_general, "control_manual/master_enable")) {
        if (fbdo_general.intData() == 0) {
            return false; // ปิด Manual -> ให้ไปทำ Auto
        }
    } else {
        return false; // อ่านไม่ได้ -> ให้ทำ Auto เพื่อความปลอดภัย
    }

    // ==========================================
    //  เข้าสู่โหมด MANUAL (master_enable = 1)
    // ==========================================
    
    // 2. จัดการ RELAY (อ่านทีเดียวยกพวง)
    if (Firebase.RTDB.getJSON(&fbdo_relay, "Device_Relay")) {
        FirebaseJson &json = fbdo_relay.jsonObject();
        FirebaseJsonData result;

        // Helper Lambda เพื่อลดโค้ดซ้ำ (ดึงค่า -> สั่ง DeviceManager)
        auto setDev = [&](const char* key, int index) {
            json.get(result, key);
            if (result.success) manager.setRelay(index, result.to<int>() == 1);
        };

        // --- Mapping ตาม Array ใน DeviceManager.h ---
        setDev("Light1", 0);
        setDev("Light2", 1);
        setDev("Light3", 2);

        setDev("OX1", 3);
        setDev("OX2", 4);
        setDev("OX3", 5);

        setDev("Pump1", 6); // Base
        setDev("Pump2", 7); // A
        setDev("Pump3", 8); // B
        setDev("Pump4", 9); // Acid

        setDev("SOI1", 10); // Sample 1
        setDev("SOI2", 11); // Sample 2
        setDev("SOI3", 12); // Sample 3
        setDev("SOI4", 13); // Fill 1
        setDev("SOI5", 14); // Fill 2
        setDev("SOI6", 15); // Fill 3
    }

    // 3. จัดการ PWM / Percent (Pumps, Fans, Heaters)
    if (Firebase.RTDB.getJSON(&fbdo_percent, "control_percent")) {
        FirebaseJson &json = fbdo_percent.jsonObject();
        FirebaseJsonData resVal, resOn;

        // --- Evap Pump ---
        json.get(resVal, "evap-pump");
        json.get(resOn, "evap-pump-on-off");
        if(resVal.success && resOn.success) {
            manager.setPump(resVal.to<int>(), resOn.to<int>() == 1);
        }

        // --- Vent Fan ---
        json.get(resVal, "vent-fan");
        json.get(resOn, "vent-fan-on-off");
        if(resVal.success && resOn.success) {
            manager.setFan(resVal.to<int>(), resOn.to<int>() == 1);
        }

        // --- Heater 1 ---
        json.get(resVal, "heater1");
        json.get(resOn, "heater1-on-off");
        if(resVal.success && resOn.success) {
            manager.setHeater(1, resVal.to<int>(), resOn.to<int>() == 1);
        }

        // --- Heater 2 ---
        json.get(resVal, "heater2");
        json.get(resOn, "heater2-on-off");
        if(resVal.success && resOn.success) {
            manager.setHeater(2, resVal.to<int>(), resOn.to<int>() == 1);
        }
    }

    return true; // บอก Main Loop ว่า "ฉันทำ Manual อยู่นะ อย่าเพิ่งทำ Auto"
}

bool isFirebaseReady() {
  return Firebase.ready();
}