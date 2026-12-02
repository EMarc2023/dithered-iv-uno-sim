// Polling (millis) vs Timer1-flag sampling with a fake clock. The loop() pass time is an assumption.
// Used by sim_sampling and the unit tests.
#pragma once
#include <cmath>
#include <random>
#include <vector>

namespace sampling {

struct Params {
  double pass_min_ms = 0.5;   // shortest loop() pass: assumed I2C LCD write + printing time
  double pass_max_ms = 10.0;  // longest loop() pass: assumed
  unsigned seed = 12345;      // std::mt19937 seed
  int n_samples = 1000;       // readings per method
  long interval_ms = 1000;    // polling interval, and the Timer1 period (OCR1A 15624, prescaler 1024, exact)
};

// Sequence of loop() pass start times. Each pass lasts a uniform random time in [pass_min_ms, pass_max_ms].
// Every pass is given the same cost, including passes that do no reading (a deliberately simple model).
class Passes {
 public:
  explicit Passes(const Params &p) : g_(p.seed), u_(p.pass_min_ms, p.pass_max_ms) {}
  double next() {
    const double s = t_;
    t_ += u_(g_);
    return s;
  }

 private:
  std::mt19937 g_;
  std::uniform_real_distribution<double> u_;
  double t_ = 0;  // start time of the next pass, ms
};

// Polling, as in src/main.cpp: if (millis() - lastRead >= interval) { lastRead = millis(); read... }
// millis() is an integer number of ms (floor of the fake clock).
inline std::vector<double> runPolling(const Params &p) {
  Passes passes(p);
  std::vector<double> t;
  long lastRead = 0;
  while (static_cast<int>(t.size()) < p.n_samples) {
    const double s = passes.next();
    const long now = static_cast<long>(std::floor(s));
    if (now - lastRead >= p.interval_ms) {
      lastRead = now;
      t.push_back(s);
    }
  }
  return t;
}

// Interrupt: Timer1 compare match at exactly k * interval sets a flag; loop() acts at the start of its next pass.
inline std::vector<double> runInterrupt(const Params &p) {
  Passes passes(p);
  std::vector<double> t;
  double tick = static_cast<double>(p.interval_ms);
  while (static_cast<int>(t.size()) < p.n_samples) {
    const double s = passes.next();
    if (s >= tick) {  // latency = s - tick, does not move the next tick
      t.push_back(s);
      tick += static_cast<double>(p.interval_ms);
    }
  }
  return t;
}

struct Stats {
  double mean, sd, mn, mx;
};

// Mean, sample standard deviation (n - 1), min and max. Needs at least two values.
inline Stats stats(const std::vector<double> &v) {
  double m = 0;
  double mn = v[0];
  double mx = v[0];
  for (const double x : v) {
    m += x;
    if (x < mn) mn = x;
    if (x > mx) mx = x;
  }
  m /= static_cast<double>(v.size());
  double q = 0;
  for (const double x : v) q += (x - m) * (x - m);
  return {m, std::sqrt(q / static_cast<double>(v.size() - 1)), mn, mx};
}

}  // namespace sampling
