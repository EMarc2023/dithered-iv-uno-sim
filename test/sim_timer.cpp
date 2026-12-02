// Modeled arithmetic for AVR timer compare values at 16 MHz. Not a measurement, and it does not
// run any register code. The firmware (src/main.cpp) is not changed by this file.
// Timer1 (16-bit, CTC): period = prescaler * (OCR1A + 1) / 16 MHz, prescaler 1/8/64/256/1024.
// Timer2 (8-bit, CTC): same formula, prescaler 1/8/32/64/128/256/1024, count 1..256.
// Timer0 is used by millis()/delay() on the Uno and must not be changed, so it is not searched.
// Build: g++ -std=c++17 -Wall -o sim_timer sim_timer.cpp && ./sim_timer
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

const double F_CPU = 16e6;  // Hz, Uno crystal/resonator, assumed exact here

struct Best { int presc = 0; long count = 0; double period = 0, err_ppm = 0; };

// Brute force: every prescaler and every count 1..max_count; keep the smallest |error|.
// On a tie (same error) the larger prescaler wins: the search is ascending and ties replace the earlier hit.
Best search(double target_s, const std::vector<int>& prescalers, long max_count) {
  Best b;
  double best_abs = 1e300;
  for (int p : prescalers)
    for (long n = 1; n <= max_count; ++n) {          // n = OCR + 1
      double per = (double)p * n / F_CPU;
      double e = std::fabs(per - target_s) * F_CPU;   // error in CPU cycles, compared with a small tolerance
      if (e <= best_abs + 1e-6) {
        best_abs = std::fmin(e, best_abs); b.presc = p; b.count = n; b.period = per;
        b.err_ppm = (per - target_s) / target_s * 1e6;
      }
    }
  return b;
}

int main() {
  const std::vector<int> P1 = {1, 8, 64, 256, 1024};
  const std::vector<int> P2 = {1, 8, 32, 64, 128, 256, 1024};
  struct T { const char* name; double s; };
  const T targets[] = {{"1 s", 1.0}, {"500 ms", 0.5}, {"100 ms", 0.1}, {"10 ms", 0.01},
                       {"1 ms (1 kHz)", 1e-3}, {"100 us", 100e-6},
                       {"7 ms", 7e-3}, {"333.3 ms", 0.3333}, {"12.345 ms", 0.012345},
                       {"5 s (too long)", 5.0}};
  printf("MODELED ARITHMETIC, not a measurement of a real Uno.\n");
  printf("F_CPU %.0f Hz. Timer1: 16-bit CTC, OCR1A 0..65535 (count 1..65536). Timer2: 8-bit CTC, count 1..256.\n", F_CPU);
  printf("Timer0 is used by millis()/delay(): not searched and not to be changed.\n");
  printf("Limits: Timer1 shortest %.4g us, longest %.6g s. Timer2 shortest %.4g us, longest %.6g ms.\n\n",
         1.0 / F_CPU * 1e6, 1024.0 * 65536 / F_CPU, 1.0 / F_CPU * 1e6, 1024.0 * 256 / F_CPU * 1e3);

  printf("%-15s | %-34s | %-34s\n", "target", "Timer1 (best)", "Timer2 (best)");
  printf("%-15s | %5s %6s %12s %9s | %5s %6s %12s %9s\n", "", "presc", "OCR1A", "period (ms)", "err ppm",
         "presc", "OCR2A", "period (ms)", "err ppm");
  std::filesystem::create_directories("plots");
  FILE* f = fopen("plots/timer.csv", "w");
  if (!f) { perror("plots/timer.csv"); return 1; }
  fprintf(f, "idx,target,target_s,t1_presc,t1_ocr,t1_period_s,t1_err_ppm,t1_abs_err_ppm,t1_log10_1p_err,t2_presc,t2_ocr,t2_period_s,t2_err_ppm\n");
  int idx = 0;
  for (const T& t : targets) {
    Best a = search(t.s, P1, 65536), c = search(t.s, P2, 256);
    printf("%-15s | %5d %6ld %12.6f %9.2f | %5d %6ld %12.6f %9.0f\n", t.name, a.presc, a.count - 1,
           a.period * 1e3, a.err_ppm, c.presc, c.count - 1, c.period * 1e3, c.err_ppm);
    fprintf(f, "%d,%s,%.9g,%d,%ld,%.9g,%.4f,%.4f,%.4f,%d,%ld,%.9g,%.2f\n", ++idx, t.name, t.s, a.presc,
            a.count - 1, a.period, a.err_ppm, std::fabs(a.err_ppm), std::log10(1 + std::fabs(a.err_ppm)), c.presc, c.count - 1, c.period, c.err_ppm);
  }
  fclose(f);

  // Formula checks
  Best one = search(1.0, P1, 65536), khz = search(1e-3, P1, 65536);
  bool ok1 = one.presc == 1024 && one.count - 1 == 15624 && std::fabs(one.err_ppm) < 1e-6;
  bool ok2 = khz.presc == 64 && khz.count - 1 == 249 && std::fabs(khz.err_ppm) < 1e-6;
  printf("\nCheck 1 s:  16 MHz / 1024 = %.0f Hz, OCR1A = 15625 - 1 = 15624 -> %s\n", F_CPU / 1024, ok1 ? "OK (exact)" : "MISMATCH");
  printf("Check 1 kHz: 16 MHz / 64 = %.0f Hz, OCR1A = 250 - 1 = 249 -> %s\n", F_CPU / 64, ok2 ? "OK (exact)" : "MISMATCH");
  double c333 = 0.3333 * F_CPU / 256;
  printf("Check 333.3 ms: 0.3333 * 16e6 / 256 = %.2f counts, nearest 20831 -> error %.1f ppm (formula), see table\n", c333,
         (20831.0 / c333 - 1) * 1e6);

  // Sweep for the plot: log-spaced targets, best period reachable by each timer
  FILE* g = fopen("plots/timer_sweep.csv", "w");
  if (!g) { perror("plots/timer_sweep.csv"); return 1; }
  fprintf(g, "log10_target_s,log10_t1_period_s,log10_t2_period_s,t1_abs_err_ppm,t2_abs_err_ppm\n");
  for (int i = 0; i <= 60; ++i) {
    double s = std::pow(10.0, -5.0 + i * (6.0 / 60));   // 10 us to 10 s
    Best a = search(s, P1, 65536), c = search(s, P2, 256);
    fprintf(g, "%.4f,%.6f,%.6f,%.3f,%.3f\n", std::log10(s), std::log10(a.period), std::log10(c.period),
            std::fabs(a.err_ppm), std::fabs(c.err_ppm));
  }
  fclose(g);
  printf("\nWrote plots/timer.csv and plots/timer_sweep.csv\n");
  return (ok1 && ok2) ? 0 : 1;
}
