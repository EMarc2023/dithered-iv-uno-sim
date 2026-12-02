// Pure temperature and display logic. No Arduino or hardware dependencies, so it can be unit tested on a host.
// Header-only on purpose: the host simulations build with a single g++ command and need no extra source files.
#pragma once
#include <stddef.h>
#include <stdio.h>

namespace temperature {

constexpr float DISCONNECTED_C = -127.0f;    // DallasTemperature's DEVICE_DISCONNECTED_C
constexpr float POWER_ON_DEFAULT_C = 85.0f;  // DS18B20 scratchpad value before any conversion finishes

// True if a reading is not a real measurement: sensor missing, or the power-on default left in the scratchpad.
inline bool isSensorError(float c) { return c == DISCONNECTED_C || c == POWER_ON_DEFAULT_C; }

inline float celsiusToFahrenheit(float c) { return c * 9.0f / 5.0f + 32.0f; }

// Copy text into out, padded with spaces to outSize - 1 characters (truncated if longer), so a LCD line is
// fully overwritten. Does nothing if outSize is 0.
inline void padLine(char *out, size_t outSize, const char *text) {
  if (outSize == 0) return;
  snprintf(out, outSize, "%-*s", static_cast<int>(outSize - 1), text);
}

// Build the second LCD line from already formatted temperature strings, for example "25.1 C  77.1 F".
inline void formatReading(char *out, size_t outSize, const char *cStr, const char *fStr) {
  snprintf(out, outSize, "%s C  %s F", cStr, fStr);
}

}  // namespace temperature
