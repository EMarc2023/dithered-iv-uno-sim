// Mock DS18B20: a conversion requested at time t is finished 750 ms later (12 bit).
// getTempCByIndex() returns g_sensorC (value at read time) if a finished conversion exists,
// else 85.0 (the power-on default), like the real scratchpad.
#pragma once
#include "OneWire.h"
#include "Arduino.h"
#define DEVICE_DISCONNECTED_C -127.0f
inline int g_deviceCount = 1;  // number of sensors found on the bus; tests set 0 to simulate a missing sensor
extern float g_sensorC;
struct DallasTemperature {
  bool requested = false;
  uint64_t request_us = 0;
  DallasTemperature(OneWire *) {}
  void begin() {}
  void setResolution(uint8_t) {}
  void setWaitForConversion(bool) {}
  void requestTemperatures() {
    requested = true;
    request_us = g_us;
  }
  int getDeviceCount() { return g_deviceCount; }
  float getTempCByIndex(int) {
    if (requested && g_us - request_us >= 750000) return g_sensorC;
    return 85.0f;
  }
};
