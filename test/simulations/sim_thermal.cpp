// Modelled thermal transient of a DS18B20: bare TO-92 vs waterproof probe, with self-heating.
// Lumped RC chain (die -> body -> [sheath] -> still air), RK4 fixed step. Estimates, not measurements.
// Build: g++ -std=c++17 -Wall -o sim_thermal sim_thermal.cpp && ./sim_thermal
#include "analog_models.h"
#include "models.h"

const double P_CONV = 5e-3;                   // W, 1 mA x 5 V while converting
const double T_CONV = 0.75, T_CYC = 1.0;      // s, 12-bit conversion time, read once per second
const double LSB_T = analog::DS18B20_STEP_C;  // C, DS18B20 12-bit resolution
const double T_START = 20.0, T_HOT = 30.0, T_STEP = 400.0, T_END = 1000.0;  // C, C, s, s
const double DT = 5e-3;                                                     // s
const int NS = 1000;                                                        // one reading per second

static double q(double t) { return analog::ds18b20Quantize(t); }

// Simulates one package with and without self-heating. Records die temperature at the end of each
// conversion (the moment the firmware would read it). Also returns mean die rise over the last 100 s.
static void run(const Chain &c, double die[], double dieNo[], double *meanRise, double *t63) {
  double A[3], B[3];
  for (int i = 0; i < 3; i++) A[i] = B[i] = T_START;
  const int steps = (int)lround(T_END / DT), per = (int)lround(T_CYC / DT), conv = (int)lround(T_CONV / DT);
  double sum = 0;
  long cnt = 0;
  *t63 = -1;
  for (int k = 0; k < steps; k++) {
    double t = k * DT, Tair = t >= T_STEP ? T_HOT : T_START;
    double P = (k % per) < conv ? P_CONV : 0;
    chain_rk4(c, A, Tair, P, DT);
    chain_rk4(c, B, Tair, 0, DT);
    t += DT;
    if (k % per == conv - 1) {
      int s = k / per;
      if (s < NS) {
        die[s] = A[0];
        dieNo[s] = B[0];
      }
    }
    if (*t63 < 0 && t >= T_STEP && B[0] >= T_START + 0.6321 * (T_HOT - T_START)) *t63 = t - T_STEP;
    if (t <= T_STEP && t > T_STEP - 100) {
      sum += A[0] - B[0];
      cnt++;
    }
  }
  *meanRise =
      sum / static_cast<double>(cnt);  // mean self-heating rise over the 100 s before the room step (both at 20 C)
}

int main() {
  printf("MODELLED ESTIMATES, not measurements. RK4, dt = %.0f ms.\nAssumed values:\n", DT * 1e3);
  printf("  Bare TO-92:  die 0.005 J/K, body 0.1 J/K; die->body 20 K/W, body->air 180 K/W (200 K/W total)\n");
  printf(
      "  Probe:       adds stainless sheath 0.7 J/K; die->body 20, body->sheath 30, sheath->air 106 K/W (156 K/W "
      "total)\n");
  printf(
      "  Self-heating: %.0f mW (1 mA x 5 V) for %.2f s of every %.0f s; mean %.2f mW. Reading taken at end of each "
      "conversion.\n",
      P_CONV * 1e3, T_CONV, T_CYC, P_CONV * T_CONV / T_CYC * 1e3);
  printf(
      "  Room air %.0f C, steps to %.0f C at t = %.0f s. Power on at t = 0 with sensor at room temperature. Resolution "
      "%.4f C.\n\n",
      T_START, T_HOT, T_STEP, LSB_T);

  // Integrator check: one RC node (C = 0.1 J/K, R = 180 K/W, tau = 18 s) must reach 63.2 % at 18 s.
  Chain one = {1, {0.1, 0, 0}, {180, 0, 0}};
  double T1[3] = {0, 0, 0};
  double t1 = -1;
  for (int k = 0; k < 20000; k++) {
    chain_rk4(one, T1, 1.0, 0, DT);
    if (t1 < 0 && T1[0] >= 0.6321205588) t1 = (k + 1) * DT;
  }
  printf("Integrator check, single RC (tau = R*C = 18.00 s): reaches 63.21 %% at %.2f s\n\n", t1);

  static double bd[NS], bn[NS], pd[NS], pn[NS];
  double rb, rp, t63b, t63p;
  run(BARE_TO92, bd, bn, &rb, &t63b);
  run(PROBE, pd, pn, &rp, &t63p);
  printf("%-14s | %10s | %12s | %10s | %12s | %14s\n", "package", "R_th K/W", "Elmore tau s", "t63 sim s",
         "self-heat C", "analytic C");
  printf("---------------+------------+--------------+------------+--------------+---------------\n");
  const Chain *cs[2] = {&BARE_TO92, &PROBE};
  const char *nm[2] = {"bare TO-92", "probe"};
  const double t63[2] = {t63b, t63p}, rise[2] = {rb, rp};
  for (int i = 0; i < 2; i++)
    printf("%-14s | %10.0f | %12.1f | %10.1f | %12.3f | %14.3f\n", nm[i], chain_Rtot(*cs[i]), chain_elmore(*cs[i]),
           t63[i], rise[i], P_CONV * T_CONV / T_CYC * chain_Rtot(*cs[i]));
  printf(
      "(t63 = time for the self-heating-free die to reach 63.2 %% of the %.0f C step; Elmore tau = sum of C x "
      "resistance-to-air, a\n"
      " good estimate of the dominant time constant when the stages are well separated. self-heat = mean die rise over "
      "the last 100 s\n"
      " before the step (the probe is still ~1 %% short of steady state at t = 400 s); analytic = mean power x "
      "R_th.)\n\n",
      T_HOT - T_START);

  FILE *f = fopen("../plots/thermal.csv", "w");
  if (!f) {
    perror("../plots/thermal.csv");
    return 1;
  }
  fprintf(f, "t_s,T_air_C,bare_C,probe_C,bare_noSH_C,probe_noSH_C,lag_bare_C,lag_probe_C,sh_bare_C,sh_probe_C\n");
  double maxLagB = 0, maxLagP = 0, endB = 0, endP = 0;
  for (int s = 0; s < NS; s++) {
    double t = s + T_CONV, air = t >= T_STEP ? T_HOT : T_START;
    double lagB = air - bn[s], lagP = air - pn[s];
    if (lagB > maxLagB) maxLagB = lagB;
    if (lagP > maxLagP) maxLagP = lagP;
    endB = bd[s] - air;
    endP = pd[s] - air;
    fprintf(f, "%.2f,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", t, air, q(bd[s]), q(pd[s]), q(bn[s]), q(pn[s]),
            lagB, lagP, bd[s] - bn[s], pd[s] - pn[s]);
  }
  fclose(f);
  printf("Peak lag after the step (air - die, no self-heating): bare %.2f C, probe %.2f C\n", maxLagB, maxLagP);
  for (double dt : {10.0, 30.0, 100.0, 300.0}) {
    int s = (int)(T_STEP + dt);
    printf("  %4.0f s after the step, reading error (measured - air): bare %+.3f C, probe %+.3f C\n", dt,
           q(bd[s]) - T_HOT, q(pd[s]) - T_HOT);
  }
  printf(
      "Final reading error at t = %.0f s: bare %+.3f C, probe %+.3f C (self-heating at the end-of-conversion sample)\n",
      T_END, endB, endP);
  printf("Wrote ../plots/thermal.csv\n");
}
