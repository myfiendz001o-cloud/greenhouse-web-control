// network/FirebaseManager.h

#ifndef FIREBASE_MANAGER_H
#define FIREBASE_MANAGER_H

#include <Arduino.h>
#include <Firebase_ESP_Client.h>
#include "core/DeviceManager.h" // ต้อง include ตัวนี้เพื่อให้รู้จัก DeviceManager

// ประกาศตัวแปร Global
extern FirebaseData fbdo_relay;
extern FirebaseData fbdo_percent;
extern FirebaseData fbdo_general;

void setupFirebase();
bool isFirebaseReady();

// *** เพิ่มฟังก์ชันนี้ *** // คืนค่า true ถ้าเป็น Manual Mode, false ถ้าเป็น Auto
bool processManualControl(DeviceManager &manager); 

#endif