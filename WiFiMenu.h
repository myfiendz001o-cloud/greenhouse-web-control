#ifndef WIFIMENU_H
#define WIFIMENU_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h> 
#include <Keypad_I2C.h>
#include <WiFi.h> // สำหรับ ESP32

class WiFiMenu {
public:
    WiFiMenu(LiquidCrystal_I2C& lcd, Keypad_I2C& keypad);
    bool handleMainMenu();
    String getSSID();
    String getPassword();

    // [เพิ่ม] ฟังก์ชันเชื่อมต่ออัตโนมัติ
    bool tryAutoConnect(); 

    // ฟังก์ชันสำหรับจัดการประวัติ WiFi
    String findSavedPassword(String targetSSID);
    void addWifiToHistory(String ssid, String pass);

private:
    // อ้างอิงถึง Hardware
    LiquidCrystal_I2C& m_lcd;
    Keypad_I2C& m_keypad; // แก้ type ให้ตรงกับ .cpp (Keypad หรือ Keypad_I2C เช็ค library ดีๆ นะครับ ปกติถ้าใช้ Keypad_I2C ต้องประกาศเป็น Keypad_I2C&)

    // ตัวแปรเก็บค่า
    String m_ssid;
    String m_password;

    // ตัวแปรจัดการสถานะเมนู
    int m_menu_cursor; 
    int m_menu_page;   

    // เมธอดจัดการเมนูหลัก
    void displayMainMenu();
    void updateMenuPage();

    // เมธอดจัดการหน้าเลือก SSID
    void handleSsidSelect();
    void displaySsidList(int num_networks, int selected, int page_start);

    // เมธอดจัดการหน้าป้อนรหัสผ่าน
    void handlePassInput();
    void displayPassInput(const String& buffer, int cx, int cy, int map_mode);
    char getCharFromMap(int c_idx, int cy, int map_mode);

    // เมธอดบันทึก
    void saveConfig();
    bool reconnectAndDisplay();

    // เมธอดช่วยเหลือ
    char waitForKeyRelease(); 
};

#endif // WIFIMENU_H