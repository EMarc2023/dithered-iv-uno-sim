// Unit tests for test/simulations/timer_model.h (AVR timer compare-value search).
#include "../simulations/timer_model.h"

#include <cmath>
#include <vector>

#include "check.h"

namespace {
const std::vector<int> P1 = {1, 8, 64, 256, 1024};
const std::vector<int> P2 = {1, 8, 32, 64, 128, 256, 1024};
}  // namespace

TEST(timer1_one_second_is_prescaler_1024_ocr_15624) {
  const timer::Best b = timer::search(1.0, P1, 65536);
  CHECK(b.presc == 1024);
  CHECK(b.count - 1 == 15624);
  CHECK_NEAR(b.err_ppm, 0.0, 1e-6);
  CHECK_NEAR(b.period, 1.0, 1e-12);
}

TEST(timer1_one_millisecond_is_prescaler_64_ocr_249) {
  const timer::Best b = timer::search(1e-3, P1, 65536);
  CHECK(b.presc == 64);
  CHECK(b.count - 1 == 249);
  CHECK_NEAR(b.err_ppm, 0.0, 1e-6);
}

TEST(ties_go_to_the_larger_prescaler) {
  // 1 s is exact with 256 x 62500 and with 1024 x 15625. The search keeps the later (larger) prescaler.
  CHECK(timer::search(1.0, P1, 65536).presc == 1024);
  // 100 us = 1600 cycles: 8 x 200, 32 x 50 and 64 x 25 are exact on Timer2.
  const timer::Best b = timer::search(100e-6, P2, 256);
  CHECK(b.presc == 64);
  CHECK(b.count == 25);
  CHECK_NEAR(b.err_ppm, 0.0, 1e-6);
}

TEST(period_equals_prescaler_times_count_over_fcpu) {
  for (const double target : {1.0, 0.5, 0.1, 0.01, 7e-3, 0.3333, 0.012345}) {
    const timer::Best b = timer::search(target, P1, 65536);
    CHECK_NEAR(b.period, b.presc * static_cast<double>(b.count) / timer::F_CPU, 1e-15);
    CHECK_NEAR(b.err_ppm, (b.period - target) / target * 1e6, 1e-6);
  }
}

TEST(target_longer_than_timer1_reaches_its_maximum) {
  const timer::Best b = timer::search(5.0, P1, 65536);
  CHECK(b.presc == 1024);
  CHECK(b.count == 65536);
  CHECK_NEAR(b.period, 1024.0 * 65536 / timer::F_CPU, 1e-12);  // 4.194304 s
  CHECK_NEAR(b.err_ppm, (4.194304 - 5.0) / 5.0 * 1e6, 1e-3);   // about -16.1 %
}

TEST(target_shorter_than_one_cycle_reaches_the_minimum) {
  const timer::Best b = timer::search(1e-8, P1, 65536);
  CHECK(b.presc == 1);
  CHECK(b.count == 1);
  CHECK_NEAR(b.period, 1.0 / timer::F_CPU, 1e-18);
}

TEST(timer2_cannot_make_one_second) {
  const timer::Best b = timer::search(1.0, P2, 256);
  CHECK_NEAR(b.period, 1024.0 * 256 / timer::F_CPU, 1e-12);  // 16.384 ms
  CHECK(b.err_ppm < -900000);
}

TEST(333_ms_target_is_not_exact_on_timer1) {
  const timer::Best b = timer::search(0.3333, P1, 65536);
  CHECK(b.presc == 256);
  CHECK(std::fabs(b.err_ppm) > 1.0);
  CHECK(std::fabs(b.err_ppm) < 50.0);
}

TEST(search_error_is_never_worse_than_any_single_choice) {
  const double target = 0.012345;
  const timer::Best b = timer::search(target, P1, 65536);
  for (const int p : P1) {
    const long n = std::lround(target * timer::F_CPU / p);
    if (n < 1 || n > 65536) continue;
    const double per = static_cast<double>(p) * static_cast<double>(n) / timer::F_CPU;
    CHECK(std::fabs(b.period - target) <= std::fabs(per - target) + 1e-12);
  }
}

TEST(empty_prescaler_list_gives_no_result) {
  const timer::Best b = timer::search(1.0, {}, 65536);
  CHECK(b.presc == 0);
  CHECK(b.count == 0);
}

int main() { return runAllTests(); }
