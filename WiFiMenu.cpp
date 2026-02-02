#include "WiFiMenu.h"
// #include "MyFunctions.h" // (สันนิษฐานว่า .h ของมึงชื่อนี้)
#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <Preferences.h>

// --- ดึงฟังก์ชัน getLCD() และ getKeypad() ---
// (ถ้ามันอยู่ใน MyFunctions.h อยู่แล้ว ก็ไม่จำเป็นต้อง extern ตรงนี้)
// extern LiquidCrystal_I2C& getLCD();
// extern Keypad_I2C& getKeypad();

// ข้อ 1: รายการเมนู 7 บรรทัด
const char *MENU_LINES[7] = {"=== wifi setting ===", "SSID (a-z,0-9)", "SSID:", "Password (a-z,0-9)", "Pass:", "Save", "Exit"};
const char *CHAR_MAP_LOWER[4] = {" a b c d e f g h i j", " k l m n o p q r s t", " u v w x y z 0 1 2 3", " 4 5 6 7 8 9        "};
const char *CHAR_MAP_UPPER[4] = {" A B C D E F G H I J", " K L M N O P Q R S T", " U V W X Y Z 0 1 2 3", " 4 5 6 7 8 9        "};
const char *CHAR_MAP_ASCII[3] = {" - _ . @ # $ % * ! ?", " ( ) [ ] { } + = ~ :", " ; , / |^ & > <"};

// --- Constructor ---
WiFiMenu::WiFiMenu(LiquidCrystal_I2C &lcd, Keypad_I2C &keypad)
    : m_lcd(lcd), m_keypad(keypad), m_menu_cursor(0), m_menu_page(0)
{
}

// ใน WiFiMenu::tryAutoConnect()
bool WiFiMenu::tryAutoConnect()
{
    Serial.println("--- Start Auto Connect ---");

    Preferences preferences;
    preferences.begin("wifi_conf", true); // true = โหมดอ่านอย่างเดียว
    m_ssid = preferences.getString("ssid", "");
    m_password = preferences.getString("pass", "");
    preferences.end();

    m_lcd.clear();
    m_lcd.print("Auto Connecting..."); // บรรทัด 0
    m_lcd.setCursor(0, 1);
    String showSSID = m_ssid.length() > 20 ? m_ssid.substring(0, 19) : m_ssid;
    m_lcd.print(showSSID); // บรรทัด 1 (ชื่อ WiFi)

    // *** [ส่วนที่แก้ไข] แทนที่ Logic การเชื่อมต่อเดิมทั้งหมด ***
    
    // 4. เริ่มเชื่อมต่อ
    if (reconnectAndDisplay())
    {
        return true; // เชื่อมต่อสำเร็จ (แสดงผลไปแล้วใน reconnectAndDisplay)
    }
    else
    {
        // 5. เชื่อมต่อล้มเหลว (แสดงผลไปแล้วใน reconnectAndDisplay)
        
        // [ตอบโจทย์ข้อ 2] ถ้าเชื่อมไม่ติด ให้สแกนหาไวไฟอื่นๆ
        // ล้างหน้าจอ "Connect Failed" แล้วแสดง prompt ใหม่ก่อน
        m_lcd.clear();
        m_lcd.print("Scanning for new...");
        delay(1000); 

        handleSsidSelect(); // ไปหน้าสแกน
        return false;
    }
}

bool WiFiMenu::handleMainMenu()
{
    m_menu_cursor = 0; // เริ่มที่ SSID:
    m_menu_page = 0;   // เริ่มที่หน้า 1

    bool in_menu = true;
    while (in_menu)
    {
        displayMainMenu();
        char key = waitForKeyRelease();

        switch (key)
        {
        case '2': // ข้อ 3.2: เลื่อนขึ้น (จาก 2)
            m_menu_cursor--;
            if (m_menu_cursor < 0)
                m_menu_cursor = 3; // วนกลับไป Exit
            break;
        case '8': // ข้อ 3.3: เลื่อนลง (จาก 8)
            m_menu_cursor++;
            if (m_menu_cursor > 3)
                m_menu_cursor = 0; // วนกลับไป SSID:
            break;
        case '*': // ข้อ 3.1: ยืนยัน
            switch (m_menu_cursor)
            {
            case 0: // SSID:
                handleSsidSelect();
                break;
            case 1: // Pass:
                handlePassInput();
                break;
            case 2: // Save
                saveConfig();
                in_menu = false; // ออกจากเมนู
                reconnectAndDisplay();
                return true;     // คืนค่าว่าบันทึกแล้ว
            case 3:              // Exit
                in_menu = false; // ออกจากเมนู
                return false;    // คืนค่าว่าไม่ได้บันทึก
            }
            break;
        }

        // ข้อ 5: อัปเดตหน้าจอตามตำแหน่งเคอร์เซอร์
        updateMenuPage();
    }
    m_lcd.clear();
    m_lcd.print("Exiting WiFi Menu...");
    delay(1000);
    return false; // ค่าเริ่มต้น
}

String WiFiMenu::getSSID()
{
    return m_ssid;
}

String WiFiMenu::getPassword()
{
    return m_password;
}

// --- เมธอด Private: จัดการเมนูหลัก ---

void WiFiMenu::updateMenuPage()
{
    // ข้อ 5: แบ่งหน้า
    if (m_menu_cursor == 0)
    {
        m_menu_page = 0;
    }
    else
    {
        m_menu_page = 1;
    }
}

void WiFiMenu::displayMainMenu()
{
    m_lcd.clear();
    m_lcd.noCursor();
    m_lcd.noBlink();

    // Map ตำแหน่งเคอร์เซอร์ (0-3) ไปยังบรรทัดที่แสดงผลบนจอ (0-3)
    int cursor_line_on_page = -1;
    if (m_menu_page == 0 && m_menu_cursor == 0)
        cursor_line_on_page = 2; // SSID:
    if (m_menu_page == 1)
    {
        if (m_menu_cursor == 1)
            cursor_line_on_page = 0; // Pass:
        if (m_menu_cursor == 2)
            cursor_line_on_page = 1; // Save
        if (m_menu_cursor == 3)
            cursor_line_on_page = 2; // Exit
    }

    if (m_menu_page == 0)
    {
        // --- หน้าที่ 1 (SSID) ---
        // (ส่วนนี้เหมือนเดิม ไม่ต้องแก้)
        m_lcd.setCursor(0, 0);
        m_lcd.print(" ");
        m_lcd.setCursor(1, 0);
        m_lcd.print(MENU_LINES[0]);

        m_lcd.setCursor(0, 1);
        m_lcd.print(" ");
        m_lcd.setCursor(1, 1);
        m_lcd.print(MENU_LINES[1]);

        m_lcd.setCursor(0, 2);
        m_lcd.print(cursor_line_on_page == 2 ? ">" : " ");

        m_lcd.setCursor(1, 2);
        String ssid_line = String(MENU_LINES[2]); // "SSID:"
        if (m_ssid.length() > 0)
        {
            ssid_line += " (" + m_ssid + ")";
        }
        if (ssid_line.length() > 19)
        {
            ssid_line = ssid_line.substring(0, 19);
        }
        m_lcd.print(ssid_line);

        m_lcd.setCursor(0, 3);
        m_lcd.print(" ");
        m_lcd.setCursor(1, 3);
        m_lcd.print(MENU_LINES[3]);
    }
    else
    {
        // --- หน้าที่ 2 (Pass, Save, Exit) ---

        // บรรทัด 0 (Pass:) <-- *** นี่คือจุดที่แก้ไข ***
        m_lcd.setCursor(0, 0);
        m_lcd.print(cursor_line_on_page == 0 ? ">" : " ");
        m_lcd.setCursor(1, 0);

        String pass_line = String(MENU_LINES[4]); // "Pass:"
        pass_line += " ";                         // เติมช่องว่าง

        // วนลูปตามความยาวของรหัสที่บันทึกไว้
        for (int i = 0; i < m_password.length(); i++)
        {
            pass_line += "*";
        }

        // ตัดข้อความถ้ามันยาวเกิน 19 ตัว (กันจอเพี้ยน)
        if (pass_line.length() > 19)
        {
            pass_line = pass_line.substring(0, 19);
        }
        m_lcd.print(pass_line);
        // --- จบการแก้ไข ---

        // บรรทัด 1 (Save)
        m_lcd.setCursor(0, 1);
        m_lcd.print(cursor_line_on_page == 1 ? ">" : " ");
        m_lcd.setCursor(1, 1);
        m_lcd.print(MENU_LINES[5]);

        // บรรทัด 2 (Exit)
        m_lcd.setCursor(0, 2);
        m_lcd.print(cursor_line_on_page == 2 ? ">" : " ");
        m_lcd.setCursor(1, 2);
        m_lcd.print(MENU_LINES[6]);

        // บรรทัด 3 (ว่าง)
    }
}
// --- เมธอด Private: จัดการหน้าเลือก SSID ---

void WiFiMenu::handleSsidSelect()
{
    // *** [ส่วนที่ต้องเพิ่ม] เคลียร์สถานะ WiFi ก่อนสแกน ***
    WiFi.mode(WIFI_STA);     // บังคับโหมด Station
    WiFi.disconnect();       // ตัดการเชื่อมต่อค้างเก่าๆ
    delay(100);              // รอให้ WiFi Module หายใจนิดนึง (สำคัญ)
    
    // ล้างค่า Scan เก่าที่อาจจะค้างอยู่
    WiFi.scanDelete();      
    // ************************************************

    m_lcd.clear();
    m_lcd.print("Scanning WiFi...");
    
    // Debug ดูใน Serial Monitor ด้วยว่าเจอกี่วง
    Serial.println("Start Scanning...");
    
    // สแกนแบบ Synchronous (รอจนกว่าจะเสร็จ)
    int n = WiFi.scanNetworks();
    
    Serial.print("Scan done, networks found: ");
    Serial.println(n);

    // [แก้เงื่อนไข] ถ้า n เป็น 0 หรือ ติดลบ (Error)
    if (n <= 0) 
    {
        m_lcd.clear();
        m_lcd.print("No networks found");
        if(n < 0) {
             // ถ้าค่าติดลบ แสดงว่า Scan Error
             m_lcd.setCursor(0, 1);
             m_lcd.print("Scan Error: ");
             m_lcd.print(n);
        }
        delay(1500);
        
        // อย่าลืมล้างค่า Scan ก่อนออก
        WiFi.scanDelete(); 
        return;
    }

    int selected = 0;
    int page_start = 0;
    bool in_ssid_menu = true;

    while (in_ssid_menu)
    {
        page_start = (selected / 3) * 3;
        displaySsidList(n, selected, page_start);

        char key = waitForKeyRelease();
        switch (key)
        {
        case '2': // เลื่อนขึ้น
            selected--;
            if (selected < 0)
                selected = n - 1;
            break;
        case '8': // เลื่อนลง
            selected++;
            if (selected >= n)
                selected = 0;
            break;
        case '*':
        {
            m_ssid = WiFi.SSID(selected);
            
            // *** ต้องเพิ่มการเช็ค Encryption ว่าต้องใช้รหัสไหม (Option เสริม) ***
            // แต่ Logic เดิมคุณโอเคแล้ว ไปต่อได้เลย

            String savedPass = findSavedPassword(m_ssid);

            m_lcd.clear();
            m_lcd.print("Selected:");
            m_lcd.setCursor(0, 1);

            String showSSID = m_ssid.length() > 20 ? m_ssid.substring(0, 19) : m_ssid;
            m_lcd.print(showSSID);

            if (savedPass != "")
            {
                m_password = savedPass;
                m_lcd.setCursor(0, 2);
                m_lcd.print("Password Found!");
                delay(1500);
            }
            else
            {
                m_password = "";
                delay(1000);
            }
            in_ssid_menu = false;
            break;
        }
        case '#': // ใช้ '#' เป็นปุ่มย้อนกลับ
        {
            in_ssid_menu = false;
            break;
        }
        }
    }
    
    // ล้างค่า Scan เมื่อเลือกเสร็จแล้วเพื่อคืน Memory
    WiFi.scanDelete();
}

void WiFiMenu::displaySsidList(int num_networks, int selected, int page_start)
{
    m_lcd.clear();
    m_lcd.setCursor(0, 0);
    m_lcd.print("Select SSID:   ");

    for (int i = 0; i < 3; i++)
    {
        int index = page_start + i;
        if (index >= num_networks)
            break;

        m_lcd.setCursor(0, i + 1);

        if (index == selected)
        {
            m_lcd.print(">");
        }
        else
        {
            m_lcd.print(" ");
        }

        String ssid_name = WiFi.SSID(index);
        if (ssid_name.length() > 18)
        {
            ssid_name = ssid_name.substring(0, 18);
        }
        m_lcd.print(ssid_name);
    }
}

// --- เมธอด Private: จัดการหน้าป้อนรหัสผ่าน ---

void WiFiMenu::handlePassInput()
{
    String buffer = m_password;
    int c_idx = 0; // horizontal index (0-9 for map, 0-1 for save/exit)
    int cy = 0;    // vertical index

    int map_mode = 0; // 0=LOWER, 1=UPPER, 2=ASCII
    bool in_pass_menu = true;

    while (in_pass_menu)
    {

        // --- 1. กำหนดขอบเขต ---
        int max_cy; // แถวสุดท้ายของ Map
        if (map_mode == 2)
            max_cy = 2; // ASCII (0,1,2)
        else
            max_cy = 3;           // L/U (0,1,2,3)
        int save_cy = max_cy + 1; // "แถว" ของปุ่ม (3 หรือ 4)

        // --- 2. จัดการ CY (ขึ้น/ลง) ---
        if (cy < 0)
            cy = save_cy; // วนจากบนไปล่าง
        if (cy > save_cy)
            cy = 0; // วนจากล่างไปบน

        // --- 3. จัดการ C_IDX (ซ้าย/ขวา) [สำคัญ] ---
        // (จัดการใน case '4'/'5' ข้างล่าง)

        // --- 4. คำนวณค่า 'cx' ที่จะส่งไปวาด ---
        // (นี่คือตรรกะใหม่ที่ฉลาดขึ้น)
        int cx_to_pass;
        if (cy == save_cy)
        {
            cx_to_pass = c_idx; // ถ้าอยู่แถว Save/Exit, ส่ง index (0 หรือ 1)
        }
        else
        {
            cx_to_pass = c_idx * 2; // ถ้าอยู่บน Map, ส่งพิกัด (0, 2, 4...)
        }

        // --- 5. วาดหน้าจอ ---
        displayPassInput(buffer, cx_to_pass, cy, map_mode); // (ส่ง cx_to_pass ไป)

        char key = waitForKeyRelease();
        switch (key)
        {
        case '2': // ขึ้น
            cy--;
            break;
        case '8': // ลง
            cy++;
            break;

        case '4': // ซ้าย
            if (cy == save_cy)
            { // ถ้าอยู่แถว Save/Exit
                c_idx--;
                if (c_idx < 0)
                    c_idx = 1; // วน (Exit -> Save)
            }
            else
            { // ถ้าอยู่บน Map
                c_idx--;
                if (c_idx < 0)
                    c_idx = 9; // วน (a -> j)
            }
            break;
        case '6': // ขวา
            if (cy == save_cy)
            { // ถ้าอยู่แถว Save/Exit
                c_idx++;
                if (c_idx > 1)
                    c_idx = 0; // วน (Save -> Exit)
            }
            else
            { // ถ้าอยู่บน Map
                c_idx++;
                if (c_idx > 9)
                    c_idx = 0; // วน (j -> a)
            }
            break;

        // (A, C, D ไม่ต้องแก้)
        case 'A':
            if (map_mode == 0)
                map_mode = 1;
            else if (map_mode == 1)
                map_mode = 0;
            else
            {
                map_mode = 0;
                cy = 0;
                c_idx = 0;
            }
            break;
        case 'C':
            if (map_mode == 2)
                map_mode = 0;
            else
                map_mode = 2;
            cy = 0;
            c_idx = 0;
            break;
        case 'D':
            if (buffer.length() > 0)
            {
                buffer.remove(buffer.length() - 1);
            }
            break;

        // --- 6. แก้ไข Case '*' (เลือก) [สำคัญ] ---
        case '*':
            if (cy == save_cy)
            { // ถ้าอยู่แถว Save/Exit

                if (c_idx == 0)
                {                        // c_idx 0 คือ "Save"
                    m_password = buffer; // บันทึกรหัส
                    in_pass_menu = false;
                }
                else
                {                         // c_idx 1 คือ "Exit"
                    in_pass_menu = false; // ออก (ไม่บันทึก)
                }
            }
            else
            { // ถ้าอยู่บน Map (ทำงานปกติ)
                char c = getCharFromMap(c_idx, cy, map_mode);
                if (c != 0 && c != ' ')
                {
                    buffer += c;
                }
            }
            break;
        }
        // --- สิ้นสุดการแก้ไข c_idx (บังคับให้อยู่ในขอบเขต) ---
        if (cy == save_cy)
        {
            if (c_idx > 1)
                c_idx = 1;
        }
        else
        {
            if (c_idx > 9)
                c_idx = 9;
        }
    }
}

void WiFiMenu::displayPassInput(const String &buffer, int cx, int cy, int map_mode)
{
    m_lcd.clear();

    m_lcd.noCursor();
    m_lcd.noBlink();

    // --- 1. แสดง Input Buffer (บรรทัด 0) ---
    m_lcd.setCursor(0, 0);
    m_lcd.print("Pass: ");
    int max_pass_chars = 14;
    if (buffer.length() <= max_pass_chars)
    {
        m_lcd.print(buffer);
    }
    else
    {
        m_lcd.print(buffer.substring(buffer.length() - max_pass_chars));
    }

    // --- 2. เลือก Map และกำหนดค่า ---
    const char **map;
    int map_rows;
    if (map_mode == 0)
    {
        map = CHAR_MAP_LOWER;
        map_rows = 4;
    }
    else if (map_mode == 1)
    {
        map = CHAR_MAP_UPPER;
        map_rows = 4;
    }
    else
    {
        map = CHAR_MAP_ASCII;
        map_rows = 3;
    }
    int save_cy = map_rows;
    int display_page = cy / 3;

    // --- 3. วาด Map (หน้า 1) หรือ ปุ่ม (หน้า 2) ---
    if (display_page == 0)
    {
        // ********* หน้าที่ 1 (แสดงแถว 0, 1, 2) *********
        m_lcd.setCursor(0, 1);
        m_lcd.print(map[0]);
        m_lcd.setCursor(0, 2);
        m_lcd.print(map[1]);
        m_lcd.setCursor(0, 3);
        m_lcd.print(map[2]);

        // วาดเคอร์เซอร์ '>' (cx คือ 0, 2, 4...)
        m_lcd.setCursor(cx, (cy % 3) + 1);
        m_lcd.print(">");
    }
    else
    {
        // ********* หน้าที่ 2 (แสดงแถว 3 และ/หรือ Save/Exit) *********

        // (นี่คือ 'button_row' ที่มึงแก้มา ดีแล้ว)
        int button_row = 1; // (Default for ASCII)

        if (map_rows == 4)
        { // ถ้าเป็น L/U (มี 4 แถว)
            // วาดแถวที่ 4 (index 3) ลงบนบรรทัด 1
            m_lcd.setCursor(0, 1);
            m_lcd.print(map[3]);

            if (cy == 3)
            {                           // ถ้าเคอร์เซอร์อยู่ที่แถว 3
                m_lcd.setCursor(cx, 1); // (cx คือ 0, 2, 4...)
                m_lcd.print(">");
            }
            button_row = 3; // *** ย้ายปุ่มไปบรรทัด 3 (แถว 4) ตามที่มึงแก้ ***
        }

        // --- 4. วาดปุ่ม Save และ Exit (นี่คือส่วนที่เพิ่ม) ---
        // (เมื่อ cy == save_cy)
        // cx ที่รับมาตอนนี้คือ c_idx (0 หรือ 1)

        // 1. วาดปุ่ม Save (เริ่มที่ช่อง 2)
        m_lcd.setCursor(3, button_row);
        if (cy == save_cy && cx == 0)
        {                          // cx == 0 คือ Save
            m_lcd.print("[Save]"); // 6 ตัว
        }
        else
        {
            m_lcd.print(" Save "); // 6 ตัว
        }

        // 2. วาดปุ่ม Exit (เริ่มที่ช่อง 10)
        m_lcd.setCursor(11, button_row);
        if (cy == save_cy && cx == 1)
        {                          // cx == 1 คือ Exit
            m_lcd.print("[Exit]"); // 6 ตัว
        }
        else
        {
            m_lcd.print(" Exit "); // 6 ตัว
        }
    }
}

char WiFiMenu::getCharFromMap(int c_idx, int cy, int map_mode)
{
    const char **map;

    // --- 1. เลือก Map ที่ถูกต้อง ---
    if (map_mode == 0)
    {
        map = CHAR_MAP_LOWER;
    }
    else if (map_mode == 1)
    {
        map = CHAR_MAP_UPPER;
    }
    else
    {
        map = CHAR_MAP_ASCII;
    }

    // --- 2. (ป้องกัน Error) ตรวจสอบว่า cy อยู่ในขอบเขตของ Map นั้นๆ
    if (map_mode == 2 && cy > 2)
        return 0; // ASCII มีแค่ 3 แถว (0,1,2)
    if (map_mode != 2 && cy > 3)
        return 0; // L/U มี 4 แถว (0,1,2,3)

    // --- 3. คำนวณตำแหน่งตัวอักษร (เหมือนเดิม) ---
    // c_idx คือ 0-9
    int char_index = (c_idx * 2) + 1; // (idx 0 -> char 1), (idx 1 -> char 3)

    if (char_index < strlen(map[cy]))
    {
        return map[cy][char_index];
    }
    return 0; // คืนค่า null (ถ้าเกิดข้อผิดพลาด)
}

// --- เมธอด Private: อื่นๆ ---
bool WiFiMenu::reconnectAndDisplay()
{
    Serial.println("--- Start Connection Attempt ---");

    // [เพิ่ม] 1. เคลียร์หน้าจอ และแสดงข้อความเริ่มเชื่อมต่อ (แทนโค้ดใน saveConfig)
    m_lcd.clear();
    m_lcd.print("Connecting..."); // ใช้คำนี้เพื่อสื่อว่ากำลังเชื่อมต่อ
    m_lcd.setCursor(0, 1);
    String showSSID = m_ssid.length() > 20 ? m_ssid.substring(0, 19) : m_ssid;
    m_lcd.print(showSSID); // แสดงชื่อ WiFi ที่กำลังเชื่อมต่อ

    // 2. เคลียร์ค่า WiFi เก่าก่อนเชื่อมต่อใหม่ เพื่อกันเอ๋อ
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);

    // 3. เริ่มเชื่อมต่อ (ใช้ค่าจาก m_ssid, m_password)
    Serial.println("Connecting to WiFi...");
    WiFi.begin(m_ssid.c_str(), m_password.c_str());

    int timeout = 0;
    m_lcd.setCursor(0, 2); //

    // รอสูงสุด 10 วินาที (200 * 50ms)
    while (WiFi.status() != WL_CONNECTED && timeout < 200)
    {
        delay(50);
        yield();

        if (WiFi.status() == WL_CONNECTED)
        {
            break; 
        }

        // แสดงจุดทุกๆ 10 รอบ (คือทุกๆ 500ms)
        if (timeout % 10 == 0)
        {
            m_lcd.print(".");
            Serial.print(".");
        }

        timeout++;
    }
    Serial.println();

    // 5. เช็คผลลัพธ์
    if (WiFi.status() == WL_CONNECTED) { /* ... */ return true; }
    else { /* ... */ return false; }
}

void WiFiMenu::saveConfig()
{
    m_lcd.clear();
    m_lcd.print("Saving config...");
    Preferences preferences;
    preferences.begin("wifi_conf", false);
    preferences.putString("ssid", m_ssid);
    preferences.putString("pass", m_password);
    preferences.end();
    addWifiToHistory(m_ssid, m_password);
}

char WiFiMenu::waitForKeyRelease()
{
    char key = NO_KEY;
    while (key == NO_KEY)
    {
        key = m_keypad.getKey();
        delay(20); // Debounce
    }
    // รอจนกว่าปุ่มจะถูกปล่อย
    while (m_keypad.getKey() != NO_KEY)
    {
        delay(20);
    }
    return key;
}

String WiFiMenu::findSavedPassword(String targetSSID)
{
    Preferences prefs;
    prefs.begin("wifi_db", true); // โหมดอ่านอย่างเดียว (Namespace: wifi_db)

    // วนหาใน 5 ช่องเก็บ (slot 0 ถึง 4)
    for (int i = 0; i < 5; i++)
    {
        String s_key = "ssid_" + String(i);
        String p_key = "pass_" + String(i);

        String saved_ssid = prefs.getString(s_key.c_str(), "");

        if (saved_ssid == targetSSID)
        {
            String saved_pass = prefs.getString(p_key.c_str(), "");
            prefs.end();
            return saved_pass; // เจอแล้ว! คืนค่ารหัสผ่าน
        }
    }
    prefs.end();
    return ""; // ไม่เจอ
}

// ฟังก์ชันบันทึกประวัติ (แบบเลื่อนข้อมูลเก่าลง)
void WiFiMenu::addWifiToHistory(String ssid, String pass)
{
    if (ssid.length() == 0)
        return;

    Preferences prefs;
    prefs.begin("wifi_db", false); // โหมดเขียน

    // 1. เช็คก่อนว่ามีอยู่แล้วไหม ถ้ามีให้อัปเดตรหัสผ่านช่องเดิม
    for (int i = 0; i < 5; i++)
    {
        String s_key = "ssid_" + String(i);
        String saved_ssid = prefs.getString(s_key.c_str(), "");
        if (saved_ssid == ssid)
        {
            String p_key = "pass_" + String(i);
            prefs.putString(p_key.c_str(), pass);
            prefs.end();
            return; // จบการทำงาน
        }
    }

    // 2. ถ้าไม่มี ให้เลื่อนข้อมูลเก่าลง (0->1, 1->2 ...) เพื่อว่างช่อง 0 ไว้ใส่ของใหม่
    // ข้อมูลช่อง 4 (เก่าสุด) จะหายไป
    for (int i = 3; i >= 0; i--)
    {
        String current_s = "ssid_" + String(i);
        String current_p = "pass_" + String(i);
        String next_s = "ssid_" + String(i + 1);
        String next_p = "pass_" + String(i + 1);

        // ย้ายข้อมูล
        String tempS = prefs.getString(current_s.c_str(), "");
        String tempP = prefs.getString(current_p.c_str(), "");
        prefs.putString(next_s.c_str(), tempS);
        prefs.putString(next_p.c_str(), tempP);
    }

    // 3. บันทึกของใหม่ลงช่อง 0
    prefs.putString("ssid_0", ssid);
    prefs.putString("pass_0", pass);

    prefs.end();
}