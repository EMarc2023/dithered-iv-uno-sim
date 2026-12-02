// Modeled analog sensor path to the Uno 10-bit ADC (5 V ref). Not a measurement.
// Build: g++ -std=c++17 -Wall -o sim_analog sim_analog.cpp && ./sim_analog
#include <cstdio>
#include <cmath>
#include <filesystem>

const double VREF = 5.0, R_FIXED = 10e3;           // ADC ref, divider resistor (5V -- NTC -- A0 -- 10k -- GND)
const double B = 3950.0, R25 = 10e3, T0K = 298.15; // NTC beta model

int adc(double v) { int n = (int)lround(v / VREF * 1024.0); return n < 0 ? 0 : n > 1023 ? 1023 : n; }
double ntcR(double c) { return R25 * exp(B * (1.0 / (c + 273.15) - 1.0 / T0K)); }
// Divider: 5V -> NTC -> node -> 10k -> GND. Voltage at node is across the fixed resistor.
double ntcV(double c) { return VREF * R_FIXED / (R_FIXED + ntcR(c)); }
double ntcT(int n) {
  double v = n * VREF / 1024.0;
  double r = R_FIXED * (VREF - v) / v;
  return 1.0 / (1.0 / T0K + log(r / R25) / B) - 273.15;
}

int main() {
  printf("MODELED ESTIMATES. TMP36: 500 mV + 10 mV/C. LM35: 10 mV/C (0 V at 0 C, so negative C\n"
         "reads 0 on a single-supply input). NTC: 10k @25C, B=3950, 10k fixed, 5V, 10-bit ADC.\n"
         "Counts = round(V/5*1024) clamped 0..1023; one count = 4.883 mV.\n\n");
  printf("%5s | %7s %5s %7s %6s | %7s %5s %7s %6s | %7s %8s %5s %7s %6s\n", "T C",
         "TMP36 V", "cnt", "T rec", "err", "LM35 V", "cnt", "T rec", "err",
         "NTC V", "I uA", "cnt", "T rec", "err");
  for (int t = -10; t <= 50; t += 10) {
    double vt = 0.5 + 0.01 * t, vl = 0.01 * t, vn = ntcV(t), in = VREF / (ntcR(t) + R_FIXED);
    int ct = adc(vt), cl = adc(vl), cn = adc(vn);
    double tt = (ct * VREF / 1024.0 - 0.5) / 0.01, tl = cl * VREF / 1024.0 / 0.01, tn = ntcT(cn);
    printf("%5d | %7.4f %5d %7.2f %+6.2f | %7.4f %5d %7.2f %+6.2f | %7.4f %8.1f %5d %7.2f %+6.2f\n",
           t, vt, ct, tt, tt - t, vl, cl, tl, tl - t, vn, in * 1e6, cn, tn, tn - t);
  }

  // Fine sweep (0.5 C) for plots. Run from test/; writes plots/analog.csv.
  std::filesystem::create_directories("plots");
  FILE *f = fopen("plots/analog.csv", "w");
  if (!f) { perror("plots/analog.csv"); return 1; }
  fprintf(f, "T_C,tmp36_V,tmp36_cnt,tmp36_err_C,lm35_V,lm35_cnt,lm35_err_C,ntc_V,ntc_cnt,ntc_err_C,ntc_R_ohm,ntc_I_uA,ntc_T_rec_C\n");
  for (int h = -20; h <= 100; h++) {
    double t = h * 0.5, vt = 0.5 + 0.01 * t, vl = 0.01 * t, vn = ntcV(t), rn = ntcR(t), in = VREF / (rn + R_FIXED);
    int ct = adc(vt), cl = adc(vl), cn = adc(vn);
    double tt = (ct * VREF / 1024.0 - 0.5) / 0.01, tl = cl * VREF / 1024.0 / 0.01, tn = ntcT(cn);
    fprintf(f, "%.1f,%.5f,%d,%.4f,%.5f,%d,%.4f,%.5f,%d,%.4f,%.1f,%.3f,%.3f\n", t, vt, ct, tt - t, vl, cl, tl - t, vn, cn, tn - t, rn, in * 1e6, tn);
  }
  fclose(f);
  printf("\nWrote plots/analog.csv (0.5 C steps)\n");
}
