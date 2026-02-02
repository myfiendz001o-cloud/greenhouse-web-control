#include "StatusMenu.h"

StatusMenu::StatusMenu(LiquidCrystal_I2C& lcd, DeviceManager& deviceMgr, AutoController& autoCtrl)
    : m_lcd(lcd), m_deviceManager(deviceMgr), m_autoCtrl(autoCtrl) 
{
}

void StatusMenu::begin() {
    statusCursor = 0;
    updateSensorCache();
    drawStatusDashboard();
}

void StatusMenu::update() {
    // รีเฟรชหน้าจออัตโนมัติทุก 1 วินาที
    if (millis() - lastRefresh > 1000) {
        if (statusCursor == 0) drawStatusDashboard();
        else if (statusCursor >= 1 && statusCursor <= 3) drawStatusPot(statusCursor);
        else if (statusCursor == 4) drawStatusDevices();
        lastRefresh = millis();
    }
}

bool StatusMenu::handleKey(char key) {
    if (key == '#') {
        return false; // แจ้ง DisplayMenu ว่าให้ออก
    }

    if (key == '8') { // Next
        statusCursor++;
        if (statusCursor > 4) statusCursor = 0;
        lastRefresh = 0; // บังคับวาดทันที
    }
    else if (key == '2') { // Prev
        statusCursor--;
        if (statusCursor < 0) statusCursor = 4;
        lastRefresh = 0;
    }

    // Force Refresh ทันที
    update(); 
    return true; // ยังอยู่ในหน้านี้
}

void StatusMenu::updateSensorCache() {
    unsigned long now = millis();
    if (now - lastSensorRead >= 3000) {
        cachedPH = m_deviceManager.getPH();
        cachedEC = m_deviceManager.getTDS(m_autoCtrl.getCurrentTemp());
        lastSensorRead = now;
    }
}

// --- หน้า 1: ภาพรวม ---
void StatusMenu::drawStatusDashboard() {
    updateSensorCache();
    DateTime now = m_deviceManager.getCurrentTime();
    float temp = m_autoCtrl.getCurrentTemp();
    float humid = m_autoCtrl.getCurrentHumid();
    float lux = m_deviceManager.getLux();

    m_lcd.clear();
    char buf[20];
    sprintf(buf, "%02d/%02d/%04d %02d:%02d", now.day(), now.month(), now.year(), now.hour(), now.minute());
    m_lcd.setCursor(0, 0); m_lcd.print(buf);

    m_lcd.setCursor(0, 1); 
    m_lcd.print("T:"); m_lcd.print(temp, 1); m_lcd.print("C  ");
    m_lcd.print("H:"); m_lcd.print(humid, 0); m_lcd.print("%");

    m_lcd.setCursor(0, 2);
    m_lcd.print("Lux: "); m_lcd.print((int)lux);

    m_lcd.setCursor(0, 3); m_lcd.print("[2/8]Scroll [#]Back");
}

// --- หน้า 2,3,4: กระถาง ---
void StatusMenu::drawStatusPot(int potIdx) {
    updateSensorCache();
    PotConfig p = m_deviceManager.getPotConfig(potIdx);

    m_lcd.clear();
    m_lcd.setCursor(0, 0); 
    m_lcd.print("POT-"); m_lcd.print(potIdx); 
    if(p.isActive) m_lcd.print(" Status:RUN"); else m_lcd.print(" Status:STOP");

    m_lcd.setCursor(0, 1);
    m_lcd.print("pH:"); m_lcd.print(cachedPH, 1);
    m_lcd.print("  EC:"); m_lcd.print(cachedEC, 1);

    m_lcd.setCursor(0, 2);
    m_lcd.print("Day: "); 
    if(p.isActive) {
        m_lcd.print(p.currentDay); m_lcd.print("/"); m_lcd.print(p.harvestDays);
    } else {
        m_lcd.print("-/-");
    }

    m_lcd.setCursor(0, 3);
    m_lcd.print("Light: ");
    m_lcd.print(getLightHourStatus(potIdx));
}

// --- หน้า 5: อุปกรณ์ ---
void StatusMenu::drawStatusDevices() {
    m_lcd.clear();
    m_lcd.setCursor(0, 0); m_lcd.print("[ALL DEVICES STATUS]");
    
    m_lcd.setCursor(0, 1);
    for(int i=0; i<16; i++) {
        bool state = m_deviceManager.getRelayState(i);
        if(i > 0 && i % 4 == 0) m_lcd.print(" "); 
        m_lcd.print(state ? "O" : ".");
    }

    m_lcd.setCursor(0, 2);
    m_lcd.print("Pmp:"); m_lcd.print(m_deviceManager.getPumpPercent()); m_lcd.print("% ");
    m_lcd.print("Fan:"); m_lcd.print(m_deviceManager.getFanPercent()); m_lcd.print("%");

    m_lcd.setCursor(0, 3);
    m_lcd.print("Ht1:"); m_lcd.print(m_deviceManager.getHeaterPercent(1)); m_lcd.print("% ");
    m_lcd.print("Ht2:"); m_lcd.print(m_deviceManager.getHeaterPercent(2)); m_lcd.print("%");
}

String StatusMenu::getLightHourStatus(int potIdx) {
    PotConfig p = m_deviceManager.getPotConfig(potIdx);
    if (!p.isActive) return "-/-";

    DateTime now = m_deviceManager.getCurrentTime();
    int currentMin = now.hour() * 60 + now.minute();
    int startMin = p.dev_t1_start;
    
    int elapsedMin = 0;
    if (currentMin >= startMin) {
        elapsedMin = currentMin - startMin;
    }
    
    int elapsedHr = elapsedMin / 60;
    if(elapsedHr > p.lightDuration) elapsedHr = p.lightDuration;
    if(currentMin < startMin) elapsedHr = 0;

    return String(elapsedHr) + "/" + String(p.lightDuration) + "Hr";
}