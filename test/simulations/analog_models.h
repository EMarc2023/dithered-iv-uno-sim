// Shared analog models: Uno 10-bit ADC, NTC divider, TMP36/LM35, DS18B20 quantization, TPDF dither.
// Header-only so the simulations and the unit tests use the same formulas. Estimates, not measurements.
#pragma once
#include <algorithm>
#include <cmath>
#include <random>

namespace analog {

inline constexpr double VREF = 5.0;           // V, ADC reference (AVcc) as assumed by the firmware
inline constexpr double LSB = VREF / 1024.0;  // V per ADC code, 4.883 mV

// ---- Uno ADC ----------------------------------------------------------------------------------------
// Ideal 10-bit conversion of an input voltage against VREF, rounded to nearest and clamped to 0..1023.
inline int adcCode(double v) {
  const int n = static_cast<int>(std::lround(v / VREF * 1024.0));
  return n < 0 ? 0 : n > 1023 ? 1023 : n;
}

// ---- NTC thermistor in a divider: VREF -- NTC -- A0 -- R_FIXED -- GND -------------------------------------
inline constexpr double R_FIXED = 10e3;   // ohm, fixed divider resistor
inline constexpr double NTC_R25 = 10e3;   // ohm, NTC resistance at 25 C
inline constexpr double NTC_BETA = 3950;  // K, beta model constant
inline constexpr double T25_K = 298.15;   // K, 25 C

// NTC resistance at temperature c (deg C), beta model.
inline double ntcResistance(double c) { return NTC_R25 * std::exp(NTC_BETA * (1.0 / (c + 273.15) - 1.0 / T25_K)); }
// Voltage at A0, the drop across the fixed resistor.
inline double ntcDividerVoltage(double c) { return VREF * R_FIXED / (R_FIXED + ntcResistance(c)); }
// Divider current in A: the same current flows through the NTC and the fixed resistor.
inline double ntcDividerCurrent(double c) { return VREF / (ntcResistance(c) + R_FIXED); }
// Temperature (deg C) from NTC resistance, inverse of ntcResistance().
inline double ntcTemperature(double r) { return 1.0 / (1.0 / T25_K + std::log(r / NTC_R25) / NTC_BETA) - 273.15; }
// Temperature the firmware would compute from an ADC code.
inline double ntcTemperatureFromCode(int n) {
  const double v = n * VREF / 1024.0;
  const double r = R_FIXED * (VREF - v) / v;
  return ntcTemperature(r);
}
// Same formula for a non-integer count, such as the average of several dithered conversions.
inline double ntcTemperatureFromCounts(double counts) {
  const double v = counts * VREF / 1024.0;
  const double r = R_FIXED * (VREF - v) / v;
  return ntcTemperature(r);
}

// ---- TMP36 (500 mV + 10 mV/C) and LM35 (10 mV/C) -----------------------------------------------------------
inline double tmp36Voltage(double c) { return 0.5 + 0.01 * c; }
inline double lm35Voltage(double c) { return 0.01 * c; }
// Temperature from (possibly fractional) ADC counts, assuming the reference voltage is vref.
inline double tmp36Temperature(double counts, double vref) { return (counts * vref / 1024.0 - 0.5) / 0.01; }
inline double lm35Temperature(double counts, double vref) { return counts * vref / 1024.0 / 0.01; }

// ---- DS18B20 ----------------------------------------------------------------------------------------------
inline constexpr double DS18B20_STEP_C = 0.0625;  // 12-bit resolution
inline double ds18b20Quantize(double c) { return std::round(c / DS18B20_STEP_C) * DS18B20_STEP_C; }

// ---- Dither ------------------------------------------------------------------------------------------------
// Triangular-PDF dither source: the sum of two independent uniform values in [-0.5, 0.5], so +-1 in units of
// the dither amplitude, 0.408 rms. A fixed seed makes runs reproducible.
class Dither {
 public:
  explicit Dither(unsigned seed) : rng_(seed) {}
  double tpdf() {
    const double a = u_(rng_);
    const double b = u_(rng_);
    return a + b;
  }

 private:
  std::mt19937 rng_;
  std::uniform_real_distribution<double> u_{-0.5, 0.5};
};

// Average of n dithered conversions, in counts. ratio = Vin / Vref. Dither is +-1 LSB triangular.
inline double ditheredAverageCounts(double ratio, int n, Dither &dither) {
  double sum = 0;
  for (int i = 0; i < n; i++) {
    const double code = std::round(ratio * 1024.0 + dither.tpdf());
    sum += std::min(1023.0, std::max(0.0, code));
  }
  return sum / n;
}

}  // namespace analog
