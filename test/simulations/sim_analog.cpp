// Modelled analog sensor path to the Uno 10-bit ADC (5 V ref). Not a measurement.
// Build: g++ -std=c++17 -Wall -o sim_analog sim_analog.cpp && ./sim_analog
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "analog_models.h"

// NTC divider: 5V -> NTC -> node (A0) -> 10k -> GND. The voltage at A0 is across the fixed resistor.
using analog::adcCode;
using analog::ntcDividerCurrent;
using analog::ntcDividerVoltage;
using analog::ntcResistance;
using analog::ntcTemperatureFromCode;
using analog::R_FIXED;
using analog::VREF;

int main() {
  printf(
      "MODELLED ESTIMATES. TMP36: 500 mV + 10 mV/C. LM35: 10 mV/C (0 V at 0 C, so negative C\n"
      "reads 0 on a single-supply input). NTC: 10k @25C, B=3950, 10k fixed, 5V, 10-bit ADC.\n"
      "Counts = round(V/5*1024) clamped 0..1023; one count = 4.883 mV.\n\n");
  printf("%5s | %7s %5s %7s %6s | %7s %5s %7s %6s | %7s %8s %5s %7s %6s\n", "T C", "TMP36 V", "cnt", "T rec", "err",
         "LM35 V", "cnt", "T rec", "err", "NTC V", "I uA", "cnt", "T rec", "err");
  for (int t = -10; t <= 50; t += 10) {
    double vt = analog::tmp36Voltage(t), vl = analog::lm35Voltage(t), vn = ntcDividerVoltage(t),
           in = ntcDividerCurrent(t);
    int ct = adcCode(vt), cl = adcCode(vl), cn = adcCode(vn);
    double tt = analog::tmp36Temperature(ct, VREF), tl = analog::lm35Temperature(cl, VREF),
           tn = ntcTemperatureFromCode(cn);
    printf("%5d | %7.4f %5d %7.2f %+6.2f | %7.4f %5d %7.2f %+6.2f | %7.4f %8.1f %5d %7.2f %+6.2f\n", t, vt, ct, tt,
           tt - t, vl, cl, tl, tl - t, vn, in * 1e6, cn, tn, tn - t);
  }

  // Fine sweep (0.5 C) for plots. Run from test/simulations/; writes ../plots/analog.csv.
  std::filesystem::create_directories("../plots");
  FILE *f = fopen("../plots/analog.csv", "w");
  if (!f) {
    perror("../plots/analog.csv");
    return 1;
  }
  fprintf(f,
          "T_C,tmp36_V,tmp36_cnt,tmp36_err_C,lm35_V,lm35_cnt,lm35_err_C,ntc_V,ntc_cnt,ntc_err_C,ntc_R_ohm,ntc_I_uA,ntc_"
          "T_rec_C\n");
  for (int h = -20; h <= 100; h++) {
    double t = h * 0.5, vt = analog::tmp36Voltage(t), vl = analog::lm35Voltage(t), vn = ntcDividerVoltage(t),
           rn = ntcResistance(t), in = VREF / (rn + R_FIXED);
    int ct = adcCode(vt), cl = adcCode(vl), cn = adcCode(vn);
    double tt = analog::tmp36Temperature(ct, VREF), tl = analog::lm35Temperature(cl, VREF),
           tn = ntcTemperatureFromCode(cn);
    fprintf(f, "%.1f,%.5f,%d,%.4f,%.5f,%d,%.4f,%.5f,%d,%.4f,%.1f,%.3f,%.3f\n", t, vt, ct, tt - t, vl, cl, tl - t, vn,
            cn, tn - t, rn, in * 1e6, tn);
  }
  fclose(f);
  printf("\nWrote ../plots/analog.csv (0.5 C steps)\n");
}
