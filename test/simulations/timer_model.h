// AVR timer compare-value arithmetic at 16 MHz (CTC mode): period = prescaler * count / F_CPU, count = OCR + 1.
// Pure arithmetic: no register code runs. Used by sim_timer and the unit tests.
#pragma once
#include <cmath>
#include <vector>

namespace timer {

inline constexpr double F_CPU = 16e6;  // Hz, Uno crystal/resonator, assumed exact here

struct Best {
  int presc = 0;
  long count = 0;
  double period = 0;
  double err_ppm = 0;
};

// Brute force: every prescaler and every count 1..max_count; keep the smallest |error|.
// On a tie (same error) the larger prescaler wins: the search is ascending and ties replace the earlier hit.
inline Best search(double target_s, const std::vector<int> &prescalers, long max_count) {
  Best b;
  double best_abs = 1e300;
  for (const int p : prescalers) {
    for (long n = 1; n <= max_count; ++n) {  // n = OCR + 1
      const double per = static_cast<double>(p) * static_cast<double>(n) / F_CPU;
      const double e = std::fabs(per - target_s) * F_CPU;  // error in CPU cycles, compared with a small tolerance
      if (e <= best_abs + 1e-6) {
        best_abs = std::fmin(e, best_abs);
        b.presc = p;
        b.count = n;
        b.period = per;
        b.err_ppm = (per - target_s) / target_s * 1e6;
      }
    }
  }
  return b;
}

}  // namespace timer
