// Modelled effect of ADC dithering on an NTC thermistor temperature estimate, in degrees C.
// Chain: temperature -> NTC resistance -> divider voltage at A0 -> 10-bit ADC code -> temperature.
// "No dither": one conversion (averaging 64 identical codes gives the same code). "Dither": the average of 64
// conversions with +-1 LSB triangular dither. Beta model, ideal ADC, assumed values. Nothing here is measured.
// Build: g++ -std=c++17 -Wall -o sim_dither_temperature sim_dither_temperature.cpp && ./sim_dither_temperature
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "analog_models.h"

namespace {

const int N = 64;  // conversions averaged
analog::Dither ditherSource(12345);

struct Estimate {
  int code;
  double plain, dithered;  // deg C
};

Estimate estimate(double trueC) {
  const double v = analog::ntcDividerVoltage(trueC);
  Estimate e;
  e.code = analog::adcCode(v);
  e.plain = analog::ntcTemperatureFromCode(e.code);
  e.dithered = analog::ntcTemperatureFromCounts(analog::ditheredAverageCounts(v / analog::VREF, N, ditherSource));
  return e;
}

// Temperature change for one ADC code at the given temperature (deg C per code).
double degreesPerCode(double c) {
  const double n = analog::ntcDividerVoltage(c) / analog::LSB;
  return std::fabs(analog::ntcTemperatureFromCounts(n + 0.5) - analog::ntcTemperatureFromCounts(n - 0.5));
}

// Writes a fine sweep of true temperature, start + i * step for i = 0..count.
bool sweep(const char *path, double start, double step, int count) {
  FILE *f = fopen(path, "w");
  if (!f) {
    perror(path);
    return false;
  }
  fprintf(f, "T_true_C,code,T_nodither_C,T_dither_C,err_nodither_C,err_dither_C\n");
  for (int i = 0; i <= count; i++) {
    const double t = start + i * step;
    const Estimate e = estimate(t);
    fprintf(f, "%.4f,%d,%.4f,%.4f,%.4f,%.4f\n", t, e.code, e.plain, e.dithered, e.plain - t, e.dithered - t);
  }
  fclose(f);
  return true;
}

struct Stat {
  double s2 = 0, mx = 0;
  int n = 0;
  void add(double e) {
    s2 += e * e;
    n++;
    mx = std::fmax(mx, std::fabs(e));
  }
  double rms() const { return std::sqrt(s2 / n); }
};

}  // namespace

int main() {
  std::filesystem::create_directories("../plots");
  if (!sweep("../plots/dither_temperature.csv", 25.0, 0.005, 100)) return 1;
  if (!sweep("../plots/dither_temperature_hot.csv", 84.0, 0.02, 100)) return 1;

  FILE *f = fopen("../plots/dither_temperature_range.csv", "w");
  if (!f) {
    perror("../plots/dither_temperature_range.csv");
    return 1;
  }
  fprintf(f, "T_C,code,C_per_code,rms_nodither_C,rms_dither_C,max_nodither_C,max_dither_C\n");
  printf(
      "MODELLED. NTC 10k beta 3950, 10k divider, 5 V ref, ideal 10-bit ADC, +-1 LSB triangular dither, N = %d, "
      "seed 12345.\nError = estimated - true temperature, over a sweep of +-1 code width around each temperature.\n\n",
      N);
  printf("%6s %5s %9s | %10s %10s | %10s %10s\n", "T C", "code", "C/code", "rms plain", "rms dith", "max plain",
         "max dith");
  for (int t = -10; t <= 120; t += 10) {
    const double w = degreesPerCode(t);
    Stat plain, dith;
    for (int i = -100; i <= 100; i++) {
      const double tt = t + i * w / 100.0;
      const Estimate e = estimate(tt);
      plain.add(e.plain - tt);
      dith.add(e.dithered - tt);
    }
    const int code = estimate(t).code;
    fprintf(f, "%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f\n", t, code, w, plain.rms(), dith.rms(), plain.mx, dith.mx);
    printf("%6d %5d %9.4f | %10.4f %10.4f | %10.4f %10.4f\n", t, code, w, plain.rms(), dith.rms(), plain.mx, dith.mx);
  }
  fclose(f);
  printf("\nWrote ../plots/dither_temperature.csv, dither_temperature_hot.csv, dither_temperature_range.csv\n");
}
