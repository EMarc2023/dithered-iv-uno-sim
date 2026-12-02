// Modeled comparison: millis() polling vs a Timer1 CTC tick (flag set in an ISR), fake clock.
// MODEL, not a measurement. The firmware (src/main.cpp) is not changed and no AVR code runs here.
// The loop() pass time is an ASSUMPTION (see PASS_MIN_MS / PASS_MAX_MS), not a measured value.
// Build: g++ -std=c++17 -Wall -o sim_sampling sim_sampling.cpp && ./sim_sampling
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>
#include <vector>

// ---- Assumptions, easy to change ----
const double PASS_MIN_MS = 0.5;    // shortest loop() pass: assumed I2C LCD write + printing time
const double PASS_MAX_MS = 10.0;   // longest loop() pass: assumed
const unsigned SEED      = 12345;  // std::mt19937 seed
const int    N_SAMPLES   = 1000;   // readings per method
const long   INTERVAL_MS = 1000;   // polling interval, and the Timer1 period (OCR1A 15624, prescaler 1024, exact)

// Sequence of loop() pass start times. Each pass lasts a uniform random time in [PASS_MIN_MS, PASS_MAX_MS].
// Every pass is given the same cost, including passes that do no reading (a deliberately simple model).
struct Passes {
  std::mt19937 g{SEED};
  std::uniform_real_distribution<double> u{PASS_MIN_MS, PASS_MAX_MS};
  double t = 0;                                   // start time of the next pass, ms
  double next() { double s = t; t += u(g); return s; }
};

// Polling, as in src/main.cpp: if (millis() - lastRead >= 1000) { lastRead = millis(); read... }
// millis() is an integer number of ms (floor of the fake clock).
std::vector<double> run_polling() {
  Passes p; std::vector<double> t; long lastRead = 0;
  while ((int)t.size() < N_SAMPLES) {
    double s = p.next();
    long now = (long)std::floor(s);
    if (now - lastRead >= INTERVAL_MS) { lastRead = now; t.push_back(s); }
  }
  return t;
}

// Interrupt: Timer1 compare match at exactly k * 1000 ms sets a flag; loop() acts at the start of its next pass.
std::vector<double> run_interrupt() {
  Passes p; std::vector<double> t; double tick = INTERVAL_MS;
  while ((int)t.size() < N_SAMPLES) {
    double s = p.next();
    if (s >= tick) { t.push_back(s); tick += INTERVAL_MS; }   // latency = s - tick, does not move the next tick
  }
  return t;
}

struct Stats { double mean, sd, mn, mx; };
Stats stats(const std::vector<double>& v) {
  double m = 0, mn = v[0], mx = v[0];
  for (double x : v) { m += x; if (x < mn) mn = x; if (x > mx) mx = x; }
  m /= v.size();
  double q = 0; for (double x : v) q += (x - m) * (x - m);
  return {m, std::sqrt(q / (v.size() - 1)), mn, mx};
}

int main() {
  std::vector<double> tp = run_polling(), ti = run_interrupt();
  std::vector<double> ip, ii, dp, di;                      // intervals and cumulative drift
  for (int k = 1; k < N_SAMPLES; ++k) { ip.push_back(tp[k] - tp[k-1]); ii.push_back(ti[k] - ti[k-1]); }
  for (int k = 0; k < N_SAMPLES; ++k) { dp.push_back(tp[k] - tp[0] - k * (double)INTERVAL_MS);
                                        di.push_back(ti[k] - ti[0] - k * (double)INTERVAL_MS); }
  Stats sp = stats(ip), si = stats(ii);

  double mean_pass = (PASS_MIN_MS + PASS_MAX_MS) / 2;
  double resid = (PASS_MIN_MS * PASS_MIN_MS + PASS_MIN_MS * PASS_MAX_MS + PASS_MAX_MS * PASS_MAX_MS) / 3
                 / (PASS_MIN_MS + PASS_MAX_MS);            // E[d^2] / (2 E[d]) for d uniform
  printf("MODEL, not a measurement. Fake clock, no AVR code.\n");
  printf("Assumed loop() pass time: uniform %.1f to %.1f ms (I2C LCD write + printing), mean %.2f ms, seed %u.\n",
         PASS_MIN_MS, PASS_MAX_MS, mean_pass, SEED);
  printf("Samples per method: %d. Nominal interval %ld ms. Timer1: prescaler 1024, OCR1A 15624 (exact 1.000 s).\n\n", N_SAMPLES, INTERVAL_MS);
  printf("%-24s %12s %10s %10s %10s %16s\n", "method", "mean (ms)", "sd (ms)", "min (ms)", "max (ms)", "drift at N (ms)");
  printf("%-24s %12.4f %10.4f %10.3f %10.3f %16.3f\n", "polling (millis)", sp.mean, sp.sd, sp.mn, sp.mx, dp.back());
  printf("%-24s %12.4f %10.4f %10.3f %10.3f %16.3f\n", "interrupt (Timer1 flag)", si.mean, si.sd, si.mn, si.mx, di.back());
  printf("\nDrift = reading time minus (first reading time + k * 1000 ms), after k = %d.\n", N_SAMPLES - 1);

  double lat_max = 0; for (size_t k = 0; k < ti.size(); ++k) lat_max = std::fmax(lat_max, ti[k] - 1000.0 * (k + 1));
  printf("\nExpected values:\n");
  printf("  Polling mean excess over 1000 ms: simple guess = mean pass %.3f ms; renewal estimate = E[d^2]/(2E[d]) = %.3f ms\n", mean_pass, resid);
  printf("    (a pass in progress is more likely to be a long one), minus 0.5 ms because millis() truncates lastRead.\n");
  printf("    Expected mean interval about %.3f ms, simulated %.3f ms (difference %.3f ms).\n", 1000 + resid - 0.5, sp.mean, sp.mean - (1000 + resid - 0.5));
  printf("  Polling drift after %d intervals: expected about %.1f ms, simulated %.1f ms. It grows with every sample.\n",
         N_SAMPLES - 1, (N_SAMPLES - 1) * (resid - 0.5), dp.back());
  printf("  Interrupt mean = 1000 ms + (last latency - first latency) / %d = %.4f ms; drift stays within +-%.1f ms (latency only, no accumulation).\n",
         N_SAMPLES - 1, si.mean, PASS_MAX_MS);
  printf("  Interrupt latency (reading time minus tick): mean %.3f ms (expected about %.3f), max %.3f ms.\n",
         [&]{ double s = 0; for (size_t k = 0; k < ti.size(); ++k) s += ti[k] - 1000.0 * (k + 1); return s / ti.size(); }(), resid, lat_max);

  std::filesystem::create_directories("plots");
  FILE* f = fopen("plots/sampling.csv", "w");
  if (!f) { perror("plots/sampling.csv"); return 1; }
  fprintf(f, "sample,poll_t_ms,int_t_ms,poll_interval_ms,int_interval_ms,poll_drift_ms,int_drift_ms\n");
  for (int k = 0; k < N_SAMPLES; ++k)
    fprintf(f, "%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", k, tp[k], ti[k], k ? ip[k-1] : 1000.0, k ? ii[k-1] : 1000.0, dp[k], di[k]);
  fclose(f);

  // Histogram, 0.5 ms bins from 988 to 1012 ms
  const double LO = 988, W = 0.5; const int NB = 48;
  std::vector<int> hp(NB), hi(NB);
  int out_p = 0, out_i = 0;
  for (double x : ip) { int b = (int)std::floor((x - LO) / W); if (b >= 0 && b < NB) hp[b]++; else out_p++; }
  for (double x : ii) { int b = (int)std::floor((x - LO) / W); if (b >= 0 && b < NB) hi[b]++; else out_i++; }
  FILE* h = fopen("plots/sampling_hist.csv", "w");
  if (!h) { perror("plots/sampling_hist.csv"); return 1; }
  fprintf(h, "bin_center_ms,poll_count,int_count\n");
  for (int b = 0; b < NB; ++b) fprintf(h, "%.2f,%d,%d\n", LO + (b + 0.5) * W, hp[b], hi[b]);
  fclose(h);
  printf("\nHistogram outside 988..1012 ms: polling %d, interrupt %d.\n", out_p, out_i);
  printf("Wrote plots/sampling.csv and plots/sampling_hist.csv\n");
  return 0;
}
