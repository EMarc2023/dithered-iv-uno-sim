#pragma once
#include <stdint.h>
#include <string>
struct LiquidCrystal_I2C {
  std::string rows[2];
  int row = 0;
  LiquidCrystal_I2C(uint8_t, uint8_t, uint8_t) {}
  void init() {}
  void backlight() {}
  void setCursor(int, int r) { row = r; }
  void print(const char *s) { rows[row] = s; }
};
