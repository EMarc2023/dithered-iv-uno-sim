#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string>
#define F(s) (s)
inline uint64_t g_us = 0;                    // the fake clock, in microseconds
inline void mock_advance_us(uint64_t us) { g_us += us; }
inline unsigned long millis() { return (unsigned long)(g_us / 1000); }
inline unsigned long micros() { return (unsigned long)g_us; }
inline char *dtostrf(double v, int w, int p, char *out) { snprintf(out, 32, "%*.*f", w, p, v); return out; }
struct SerialMock {
  std::string out;
  void begin(long) {}
  void print(const char *s) { out += s; }
  void println(const char *s) { out += s; out += "\n"; }
};
extern SerialMock Serial;
