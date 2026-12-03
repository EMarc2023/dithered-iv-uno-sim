// Modelled 5 V rail transients: (A) power-up inrush / ringing, (B) load step vs decoupling capacitor.
// Series RLC (source R + L, bulk C with ESR) solved with fixed-step RK4. Estimates, not measurements.
// Build: g++ -std=c++17 -Wall -o sim_transient_supply sim_transient_supply.cpp && ./sim_transient_supply
#include "models.h"
#include "supply_model.h"
#include <vector>

const double I_BASE = supply::I_UNO + supply::I_LCD_LOGIC + supply::I_DS_IDLE;  // A, Uno + LCD logic + DS18B20 idle
const double I_BL = supply::I_LCD_BL, I_CONV = supply::I_DS_CONV;               // A, backlight, DS18B20 conversion
const double R_PULLUP = supply::R_PULLUP;  // ohm, 1-Wire pull-up to the rail (draws current only while bus is low)
const double V_ENABLE =
    supply::V_ENABLE;  // V, load assumed to start drawing when rail passes this (stand-in for reset release)

int main() {
  Rail rail;
  std::filesystem::create_directories("../plots");
  printf("MODELLED ESTIMATES, not measurements. RK4 fixed step.\nAssumed values:\n");
  printf("  Source %.2f V, series R %.2f ohm (cable 0.25 + polyfuse 0.75), series L %.1f uH\n", rail.Vs, rail.R,
         rail.L * 1e6);
  printf(
      "  Board bulk C %.1f uF, ESR %.0f mohm (case A); loads: Uno+LCD logic+DS idle %.3f mA, backlight %.0f mA,\n"
      "  DS18B20 conversion %.0f mA, 4.7k pull-up to rail while bus low\n\n",
      rail.C * 1e6, rail.esr * 1e3, I_BASE * 1e3, I_BL * 1e3, I_CONV * 1e3);

  // ---- A: power-up inrush -------------------------------------------------------------------
  // Source steps 0 -> 5 V at t = 0. Run 1: no load (analytic check). Run 2: load switches on in stages.
  const double dt = 20e-9, T_END = 1000e-6, T_BL = 400e-6, T_BUS = 700e-6;
  const int N = (int)lround(T_END / dt), REC = (int)lround(1e-6 / dt);
  double a[2] = {0, 0}, b[2] = {0, 0};
  bool on = false;
  FILE *f = fopen("../plots/inrush.csv", "w");
  if (!f) {
    perror("../plots/inrush.csv");
    return 1;
  }
  fprintf(f, "t_us,v_noload_V,i_noload_mA,v_load_V,i_load_mA\n");
  std::vector<double> va, ta;  // no-load node voltage for peak finding
  double vmaxLoad = 0, vAtBl = 0, vAtBus = 0;
  for (int k = 0; k <= N; k++) {
    double t = k * dt;
    Load l0;  // no load
    Load l1;
    if (on) {
      l1.Ia = I_BASE + (t >= T_BL ? I_BL : 0);
      l1.G = t >= T_BUS ? 1.0 / R_PULLUP : 0;
    }
    double v0 = node_v(rail, a, l0), v1 = node_v(rail, b, l1);
    if (!on && v1 > V_ENABLE) on = true;
    va.push_back(v0);
    ta.push_back(t);
    if (v1 > vmaxLoad) vmaxLoad = v1;
    if (k == (int)lround(T_BL / dt) - 1) vAtBl = v1;
    if (k == (int)lround(T_BUS / dt) - 1) vAtBus = v1;
    if (k % REC == 0) fprintf(f, "%.1f,%.5f,%.3f,%.5f,%.3f\n", t * 1e6, v0, a[0] * 1e3, v1, b[0] * 1e3);
    rail_rk4(rail, a, l0, rail.Vs, dt);
    rail_rk4(rail, b, l1, rail.Vs, dt);
  }
  fclose(f);
  double Rt = rail.R + rail.esr, w0 = 1 / sqrt(rail.L * rail.C), zeta = Rt / 2 * sqrt(rail.C / rail.L);
  double wd = w0 * sqrt(1 - zeta * zeta), os_an = exp(-M_PI * zeta / sqrt(1 - zeta * zeta));
  // First two local maxima of the no-load voltage.
  double pk[2] = {0, 0}, tp[2] = {0, 0};
  int np = 0;
  for (size_t i = 1; i + 1 < va.size() && np < 2; i++)
    if (va[i] > va[i - 1] && va[i] >= va[i + 1] && va[i] > rail.Vs) {
      pk[np] = va[i];
      tp[np] = ta[i];
      np++;
    }
  printf("A. Power-up inrush (source steps to 5 V at t=0)\n");
  printf(
      "  Analytic (series R+ESR = %.2f ohm): w0 = %.3e rad/s, zeta = %.3f, ring period 2pi/wd = %.2f us, overshoot = "
      "%.2f %%\n",
      Rt, w0, zeta, 2 * M_PI / wd * 1e6, os_an * 100);
  printf(
      "  Simulated no-load:   first peak %.4f V at %.2f us, overshoot = %.2f %%, ring period (peak to peak) = %.2f "
      "us\n",
      pk[0], tp[0] * 1e6, (pk[0] / rail.Vs - 1) * 100, (tp[1] - tp[0]) * 1e6);
  printf("  Analytic peak time pi/wd = %.2f us; second peak (3pi/wd) predicted %.4f V, simulated %.4f V\n",
         M_PI / wd * 1e6, rail.Vs * (1 + os_an * os_an * os_an), pk[1]);
  printf(
      "  With load: peak rail %.4f V; rail before backlight step (t=%.0f us) %.4f V; before bus-low (t=%.0f us) %.4f "
      "V\n",
      vmaxLoad, T_BL * 1e6, vAtBl, T_BUS * 1e6, vAtBus);
  double iA = I_BASE, iB = I_BASE + I_BL;
  printf("  Steady state check vs sim_supply.cpp formula Vrail = 5 - R*I:\n");
  printf("    after power-up (BL off, bus high): sim %.4f V, sim_supply case 1 = %.4f V (I = %.3f mA)\n", vAtBl,
         rail.Vs - rail.R * iA, iA * 1e3);
  printf("    after BL on (bus high):            sim %.4f V, sim_supply case 2 = %.4f V (I = %.3f mA)\n", vAtBus,
         rail.Vs - rail.R * iB, iB * 1e3);
  double vend = node_v(rail, b, Load{iB, 1.0 / R_PULLUP});
  printf(
      "    BL on + bus low (t = %.0f us):    sim %.4f V (pull-up current %.3f mA at that voltage; sim_supply fixes it "
      "at 5 V/4.7k = %.3f mA)\n\n",
      T_END * 1e6, vend, vend / R_PULLUP * 1e3, rail.Vs / R_PULLUP * 1e3);
  printf("Wrote ../plots/inrush.csv\n\n");

  // ---- B: load step vs capacitor ------------------------------------------------------------
  struct Cap {
    const char *name;
    double C, esr;
  };
  Cap caps[] = {
      {"100 nF ceramic", 100e-9, 0.02}, {"10 uF ceramic", 10e-6, 0.02}, {"100 uF electrolytic", 100e-6, 0.30}};
  const double dtb = 10e-9, TB_END = 1000e-6, T0 = 50e-6, SAMPLE = 0.5e-6;
  const int NB = (int)lround(TB_END / dtb), RB = (int)lround(SAMPLE / dtb), K0 = (int)lround(T0 / dtb);
  std::vector<std::vector<double>> dv(3);
  FILE *fs = fopen("../plots/loadstep_summary.csv", "w");
  if (!fs) {
    perror("../plots/loadstep_summary.csv");
    return 1;
  }
  fprintf(fs,
          "case,label,C_uF,ESR_mohm,dip_BL_mV,steady_BL_mV,undershoot_BL_mV,settle_BL_us,dip_conv_mV,settle_conv_us\n");
  printf(
      "B. Load step at t = %.0f us: backlight on (+%.0f mA) and DS18B20 conversion start (+%.0f mA), separate runs\n",
      T0 * 1e6, I_BL * 1e3, I_CONV * 1e3);
  printf(
      "   Series L = %.0f uH, R = %.2f ohm. Settle = last time more than 5 %% of the steady drop away from final "
      "value.\n",
      rail.L * 1e6, rail.R);
  printf("%-20s | %8s | %9s | %9s | %12s | %10s | %9s | %10s | %9s\n", "capacitor", "ESR mohm", "dip BL mV",
         "steady mV", "undershoot", "settle us", "dip 1mA", "settle us", "Z0 est mV");
  printf(
      "---------------------+----------+-----------+-----------+--------------+------------+-----------+------------+--"
      "--------\n");
  for (int c = 0; c < 3; c++) {
    Rail r = rail;
    r.C = caps[c].C;
    r.esr = caps[c].esr;
    double res[2][3];  // [step][dip, settle, steady]
    double dstep[2] = {I_BL, I_CONV};
    for (int s = 0; s < 2; s++) {
      double st[2] = {I_BASE, rail.Vs - rail.R * I_BASE};  // steady state before the step
      double v0 = node_v(r, st, Load{I_BASE, 0}), dip = 0, vfin = rail.Vs - rail.R * (I_BASE + dstep[s]);
      double steady = v0 - vfin, lastOut = 0;
      for (int k = 0; k <= NB; k++) {
        Load l{I_BASE + (k >= K0 ? dstep[s] : 0), 0};
        double d = node_v(r, st, l) - v0;
        if (k >= K0) {
          if (-d > dip) dip = -d;
          if (fabs(d - (-steady)) > 0.05 * steady) lastOut = k * dtb;
        }
        if (s == 0 && k % RB == 0) dv[c].push_back(d * 1e3);
        rail_rk4(r, st, l, rail.Vs, dtb);
      }
      res[s][0] = dip * 1e3;
      res[s][1] = (lastOut - T0) * 1e6;
      res[s][2] = steady * 1e3;
    }
    double z0 = dstep[0] * sqrt(r.L / r.C) * 1e3;
    printf("%-20s | %8.0f | %9.1f | %9.1f | %12.1f | %10.1f | %9.2f | %10.1f | %9.1f\n", caps[c].name,
           caps[c].esr * 1e3, res[0][0], res[0][2], res[0][0] - res[0][2], res[0][1], res[1][0], res[1][1], z0);
    fprintf(fs, "%d,%s,%.1f,%.0f,%.2f,%.2f,%.2f,%.1f,%.3f,%.1f\n", c + 1, caps[c].name, caps[c].C * 1e6,
            caps[c].esr * 1e3, res[0][0], res[0][2], res[0][0] - res[0][2], res[0][1], res[1][0], res[1][1]);
  }
  fclose(fs);
  FILE *fl = fopen("../plots/loadstep.csv", "w");
  if (!fl) {
    perror("../plots/loadstep.csv");
    return 1;
  }
  fprintf(fl, "t_us,dv_100nF_mV,dv_10uF_mV,dv_100uF_mV\n");
  for (size_t i = 0; i < dv[0].size(); i++)
    fprintf(fl, "%.1f,%.3f,%.3f,%.3f\n", static_cast<double>(i) * SAMPLE * 1e6, dv[0][i], dv[1][i], dv[2][i]);
  fclose(fl);
  printf(
      "(steady = R*dI = %.0f mV for the backlight step; Z0 est = dI*sqrt(L/C), the ringing amplitude when ESR and R "
      "are small.\n"
      " dip = largest drop below the pre-step rail; undershoot = dip beyond the steady drop.)\n",
      rail.R * I_BL * 1e3);
  printf("Wrote ../plots/loadstep.csv, ../plots/loadstep_summary.csv\n");
}
