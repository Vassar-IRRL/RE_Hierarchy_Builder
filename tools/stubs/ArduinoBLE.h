#pragma once
#include "Arduino.h"
enum { BLEWrite=1, BLERead=2, BLENotify=4 };
struct BLECharacteristic {
  BLECharacteristic(const char*,int,int){}
  void writeValue(const char*){} 
  bool written(){return false;}
  int valueLength(){return 0;}
  const uint8_t* value(){static uint8_t b[1]={0};return b;}
};
struct BLEService {
  BLEService(const char*){}
  void addCharacteristic(BLECharacteristic&){}
};
struct BLEDevice {
  bool connected(){return false;}
  operator bool() const {return false;}
};
struct BLEClass {
  bool begin(){return true;}
  void setLocalName(const char*){}
  void setDeviceName(const char*){}
  void setAdvertisedService(BLEService&){}
  void addService(BLEService&){}
  void advertise(){}
  BLEDevice central(){return BLEDevice();}
};
static BLEClass BLE;
