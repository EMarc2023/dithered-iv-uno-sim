// Modelled coupled system: supply rail (RLC) -> ADC reference, and self-heating -> sensor temperature.
// Three sensors share the same Uno 5 V rail: DS18B20 (digital), TMP36 (analog, absolute output) and an NTC divider
// (analog, ratiometric). ADC reference = rail (AVcc), firmware assumes 5.00 V. Estimates, not measurements.
// Build: g++ -std=c++17 -Wall -o sim_coupled sim_coupled.cpp && ./sim_coupled      (takes a few seconds)
#include <algorithm>

#include "analog_models.h"
#include "models.h"
#include "supply_model.h"

// ---- assumed values ----
const double I_BASE = supply::I_UNO + supply::I_LCD_LOGIC;  // A, Uno + LCD logic
const double I_BL = supply::I_LCD_BL, I_CONV = supply::I_DS_CONV, I_DS_IDLE = supply::I_DS_IDLE;
const double I_TMP = 50e-6;        // A, TMP36 supply current (typ 50 uA)
using analog::R_FIXED;             // NTC divider: rail -- NTC -- A0 -- 10k -- GND (constants in analog_models.h)
const double I_NTC_NOM = 0.25e-3;  // A, divider current at 25 C (5 V / 20 k), used as constant rail load
const double V_ENABLE = supply::V_ENABLE;
const double T_BL = 100.0, T_STEP = 200.0, T_END = 300.0;  // s: backlight on, room step, end
const double T_AIR0 = 25.0, T_AIR1 = 27.0;                 // C
const double DT_E = 4e-6, DT_T = 10e-3;                    // s: electrical step, thermal step
const int N_ADC = 64;  // samples averaged per reading, TPDF dither +-1 LSB, mt19937 seed 12345

analog::Dither dither(12345);
static double adcAvg(double ratio) { return analog::ditheredAverageCounts(ratio, N_ADC, dither); }
static double ntcR(double c) { return analog::ntcResistance(c); }
static double ntcT(double r) { return analog::ntcTemperature(r); }
static double tmpT(double counts, double vref_assumed) { return analog::tmp36Temperature(counts, vref_assumed); }
static double q(double t) { return analog::ds18b20Quantize(t); }

int main() {
  Rail rail;
  printf("MODELLED ESTIMATES, not measurements.\nAssumed values:\n");
  printf(
      "  Rail: 5 V source, R %.2f ohm, L %.0f uH, C %.0f uF (ESR %.0f mohm); loads: Uno+LCD logic %.1f mA, TMP36 %.0f "
      "uA,\n"
      "        NTC divider %.2f mA, backlight %.0f mA from t = %.0f s, DS18B20 conversion %.0f mA for 0.75 s of every "
      "1 s\n",
      rail.R, rail.L * 1e6, rail.C * 1e6, rail.esr * 1e3, I_BASE * 1e3, I_TMP * 1e6, I_NTC_NOM * 1e3, I_BL * 1e3, T_BL,
      I_CONV * 1e3);
  printf(
      "  Thermal: all three sensors use the bare TO-92 chain (200 K/W, tau ~19 s). Air %.0f C, steps to %.0f C at t = "
      "%.0f s.\n",
      T_AIR0, T_AIR1, T_STEP);
  printf(
      "  ADC: 10-bit, reference = rail, firmware assumes 5.00 V (TMP36 conversion) or ratio only (NTC). N = %d, TPDF "
      "dither +-1 LSB.\n",
      N_ADC);
  printf(
      "  Self-heating power: DS18B20 1 mA x Vrail while converting; TMP36 50 uA x Vrail; NTC Vrail^2 x "
      "Rntc/(10k+Rntc)^2.\n"
      "  One reading per second, taken at 0.9 s after each second (DS18B20 idle). Inrush (first ~1 ms) is in "
      "sim_transient_supply.\n\n");

  double s[2] = {0, 0}, A[3][3], B[3][3];
  for (int c = 0; c < 3; c++)
    for (int i = 0; i < 3; i++) A[c][i] = B[c][i] = T_AIR0;
  bool on = false;
  const long per_s = lround(1.0 / DT_E), per_t = lround(DT_T / DT_E), total = lround(T_END / DT_E);
  double vMin = 99, tMin = 0;
  FILE *f = fopen("../plots/coupled.csv", "w");
  if (!f) {
    perror("../plots/coupled.csv");
    return 1;
  }
  fprintf(f, "t_s,T_air_C,rail_V");
  const char *nm[3] = {"ds", "tmp36", "ntc"};
  for (int c = 0; c < 3; c++)
    fprintf(f, ",%s_total_C,%s_lag_C,%s_selfheat_C,%s_ref_C,%s_adc_C", nm[c], nm[c], nm[c], nm[c], nm[c]);
  fprintf(f, "\n");
  struct Row {
    double t, tot[3], lag[3], sh[3], ref[3], adc[3], v, air;
  };
  std::vector<Row> rows;
  double maxAbs[3][5] = {};
  for (long k = 0; k < total; k++) {
    double t = static_cast<double>(k) * DT_E;
    long tick = k % per_s;
    bool conv = on && tick < lround(0.75 / DT_E);
    Load ld;
    if (on) ld.Ia = I_BASE + I_TMP + I_NTC_NOM + (t >= T_BL ? I_BL : 0) + (conv ? I_CONV : I_DS_IDLE);
    const double v = node_v(rail, s, ld);
    if (!on && v > V_ENABLE) on = true;
    if (t > 2e-3 && v < vMin) {
      vMin = v;
      tMin = t;
    }
    rail_rk4(rail, s, ld, rail.Vs, DT_E);
    if ((k + 1) % per_t == 0) {  // thermal step, power held over the step
      long n = (k + 1) / per_t;
      double Tair = t >= T_STEP ? T_AIR1 : T_AIR0;
      double P[3] = {(conv ? I_CONV : I_DS_IDLE) * v, I_TMP * v, 0};
      double rn = ntcR(A[2][0]);
      P[2] = v * v * rn / ((R_FIXED + rn) * (R_FIXED + rn));
      for (int c = 0; c < 3; c++) {
        chain_rk4(BARE_TO92, A[c], Tair, P[c], DT_T);
        chain_rk4(BARE_TO92, B[c], Tair, 0, DT_T);
      }
      if (n % 100 == 90) {  // reading at 0.9 s of each second
        Row r;
        r.t = static_cast<double>(n) * DT_T;
        r.v = v;
        r.air = Tair;
        for (int c = 0; c < 3; c++) {
          double td = A[c][0], tb = B[c][0], ideal, read;
          if (c == 0) {
            ideal = td;
            read = q(td);
          } else if (c == 1) {
            double ratio = (0.5 + 0.01 * td) / v;  // Vout/Vref, Vout absolute, Vref = rail
            ideal = tmpT(ratio * 1024.0, 5.0);
            read = tmpT(adcAvg(ratio), 5.0);
          } else {
            double ratio = R_FIXED / (R_FIXED + ntcR(td));  // ratiometric: rail cancels
            ideal = ntcT(R_FIXED * (1 - ratio) / ratio);
            double x = adcAvg(ratio) / 1024.0;
            read = ntcT(R_FIXED * (1 - x) / x);
          }
          r.lag[c] = tb - Tair;
          r.sh[c] = td - tb;
          r.ref[c] = ideal - td;
          r.adc[c] = read - ideal;
          r.tot[c] = read - Tair;
          const double comp[5] = {r.tot[c], r.lag[c], r.sh[c], r.ref[c], r.adc[c]};
          for (int j = 0; j < 5; j++)
            if (fabs(comp[j]) > maxAbs[c][j] && r.t > 60) maxAbs[c][j] = fabs(comp[j]);
        }
        rows.push_back(r);
        fprintf(f, "%.1f,%.1f,%.5f", r.t, Tair, v);
        for (int c = 0; c < 3; c++)
          fprintf(f, ",%.4f,%.4f,%.4f,%.4f,%.4f", r.tot[c], r.lag[c], r.sh[c], r.ref[c], r.adc[c]);
        fprintf(f, "\n");
      }
    }
  }
  fclose(f);

  printf("Error stack per reading (C, reading - true air; total = lag + self-heating + reference + ADC):\n");
  printf("%6s %6s | %-7s | %7s %7s %7s %7s %7s\n", "t s", "Vrail", "sensor", "total", "lag", "selfht", "ref", "ADC");
  for (double tt : {10.9, 90.9, 110.9, 190.9, 210.9, 230.9, 299.9}) {
    for (const auto &r : rows)
      if (fabs(r.t - tt) < 0.005)
        for (int c = 0; c < 3; c++)
          printf("%6.1f %6.4f | %-7s | %+7.3f %+7.3f %+7.3f %+7.3f %+7.3f\n", r.t, r.v, nm[c], r.tot[c], r.lag[c],
                 r.sh[c], r.ref[c], r.adc[c]);
  }
  printf("\nLargest magnitude after t = 60 s (C):\n%-7s | %7s %7s %7s %7s %7s\n", "sensor", "total", "lag", "selfht",
         "ref", "ADC");
  for (int c = 0; c < 3; c++)
    printf("%-7s | %7.3f %7.3f %7.3f %7.3f %7.3f\n", nm[c], maxAbs[c][0], maxAbs[c][1], maxAbs[c][2], maxAbs[c][3],
           maxAbs[c][4]);
  // Checks
  double vBefore = 0, vAfter = 0;
  for (const auto &r : rows) {
    if (fabs(r.t - 90.9) < 0.005) vBefore = r.v;
    if (fabs(r.t - 110.9) < 0.005) vAfter = r.v;
  }
  double i1 = I_BASE + I_TMP + I_NTC_NOM + I_DS_IDLE, i2 = i1 + I_BL;
  printf(
      "\nSteady rail check (idle sample): before BL %.4f V vs 5 - R*I = %.4f V; after BL %.4f V vs %.4f V (NTC current "
      "set to 0.25 mA)\n",
      vBefore, rail.Vs - rail.R * i1, vAfter, rail.Vs - rail.R * i2);
  printf(
      "TMP36 reference effect check: error = V*(5/Vrail - 1)/0.01 with V = 0.5+0.01*T: before BL %+.3f C expected "
      "%+.3f C\n",
      [&] {
        for (const auto &r : rows)
          if (fabs(r.t - 90.9) < 0.005) return r.ref[1];
        return 0.0;
      }(),
      (0.5 + 0.01 * T_AIR0) * (5.0 / vBefore - 1) / 0.01);
  double eMin = (0.5 + 0.01 * T_AIR0) * (5.0 / vMin - 1) / 0.01;
  printf(
      "Lowest rail after start-up: %.4f V at t = %.3f s; a TMP36 sample taken at that instant would read about %+.2f C "
      "high.\n",
      vMin, tMin, eMin);
  printf("Wrote ../plots/coupled.csv\n");
}
