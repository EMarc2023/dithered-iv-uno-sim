// Unit tests for test/assembly/adc_oversample_ref.h (LFSR dither and 64-sample oversampling, the reference for
// the AVR routine adc_oversample64).
#include "../assembly/adc_oversample_ref.h"

#include <cmath>
#include <set>
#include <vector>

#include "../simulations/analog_models.h"
#include "check.h"

using namespace adc_ref;

// ---- LFSR ----
TEST(lfsr_first_steps_match_the_published_sequence) {
  // 16-bit Galois LFSR, taps 0xB400, seed 0xACE1: 0xACE1 -> 0xE270 -> 0x7138 (hand computed).
  Lfsr l;
  CHECK(l.state() == 0xACE1);
  l.step();
  CHECK(l.state() == 0xE270);
  l.step();
  CHECK(l.state() == 0x7138);
}

TEST(lfsr_has_the_maximal_period_65535_and_never_hits_zero) {
  Lfsr l;
  unsigned period = 0;
  do {
    l.step();
    CHECK(l.state() != 0);
    period++;
  } while (l.state() != LFSR_SEED && period < 70000);
  CHECK(period == 65535);
}

TEST(lfsr_sample_stream_also_has_the_full_period) {
  // Each dithered sample advances the LFSR by 16 steps. gcd(16, 65535) = 1, so all 65535 states are visited.
  Lfsr l;
  std::set<uint16_t> seen;
  for (unsigned i = 0; i < 65535; i++) {
    seen.insert(l.state());
    for (unsigned k = 0; k < 16; k++) l.step();
  }
  CHECK(seen.size() == 65535);
  CHECK(l.state() == LFSR_SEED);
}

TEST(next7_is_in_range_and_advances_eight_steps) {
  Lfsr a;
  Lfsr b;
  for (int i = 0; i < 1000; i++) {
    const uint8_t v = a.next7();
    CHECK(v < 128);
    for (unsigned k = 0; k < 8; k++) b.step();
    CHECK(a.state() == b.state());
  }
}

// ---- Dither values ----
TEST(ocr_values_never_wrap_around) {  // b1 + b2 + 1 is at most 255, so a wrap would show up as 0
  Lfsr l;
  for (int i = 0; i < 70000; i++) {
    const uint8_t o = ditherOcr(l);
    CHECK(o >= 1);
  }
}

TEST(dither_is_zero_mean_with_rms_0_408_lsb_and_triangular_shape) {
  Lfsr l;
  const int n = 65535;  // one full period of the sample stream
  double sum = 0;
  double sum2 = 0;
  int inner = 0;
  double maxAbs = 0;
  for (int i = 0; i < n; i++) {
    const double x = offsetLsb(ditherOcr(l));
    sum += x;
    sum2 += x * x;
    if (std::fabs(x) < 0.5) inner++;
    maxAbs = std::fmax(maxAbs, std::fabs(x));
  }
  CHECK_NEAR(sum / n, 0.0, 0.002);
  CHECK_NEAR(std::sqrt(sum2 / n), 0.408, 0.005);           // 1/sqrt(6) for +-1 LSB triangular
  CHECK_NEAR(static_cast<double>(inner) / n, 0.75, 0.01);  // triangular: P(|x| < 0.5) = 0.75
  CHECK(maxAbs <= 127.0 / 128.0 + 1e-12);
}

TEST(successive_dither_values_are_nearly_uncorrelated) {
  Lfsr l;
  const int n = 65535;
  std::vector<double> x(n);
  for (double &v : x) v = offsetLsb(ditherOcr(l));
  double c = 0;
  double v0 = 0;
  for (int i = 0; i + 1 < n; i++) {
    c += x[i] * x[i + 1];
    v0 += x[i] * x[i];
  }
  CHECK(std::fabs(c / v0) < 0.01);
}

TEST(offset_helper_maps_ocr_to_lsb) {
  CHECK_NEAR(offsetLsb(128), 0.0, 0.0);
  CHECK_NEAR(offsetLsb(255), 127.0 / 128.0, 1e-12);
  CHECK_NEAR(offsetLsb(1), -127.0 / 128.0, 1e-12);
}

// ---- Oversampling ----
TEST(without_dither_the_sum_is_64_times_the_code_and_the_lfsr_is_untouched) {
  Lfsr l;
  const Result r = oversample64(l, false, [](uint8_t) { return 300; });
  CHECK(r.sum == 64 * 300);
  CHECK(l.state() == LFSR_SEED);
  for (const uint8_t o : r.ocr) CHECK(o == OCR_CENTER);
}

TEST(sum_fits_in_16_bits_even_at_full_scale) {
  Lfsr l;
  const Result r = oversample64(l, true, [](uint8_t) { return 1023; });
  CHECK(r.sum == 64 * 1023);
  CHECK(r.sum == 65472);
}

TEST(dithered_readings_continue_the_lfsr_sequence) {
  Lfsr l;
  Lfsr copy;
  const Result a = oversample64(l, true, [](uint8_t) { return 100; });
  for (unsigned i = 0; i < N_SAMPLES; i++) CHECK(a.ocr[i] == ditherOcr(copy));
  const Result b = oversample64(l, true, [](uint8_t) { return 100; });
  CHECK(b.ocr[0] == ditherOcr(copy));
}

TEST(dithered_average_follows_an_input_between_codes) {
  // Input at 100.3 LSB: undithered always reads 100; the dithered 64-sample average tracks it on average.
  Lfsr l;
  const double input = 100.3;
  double err2 = 0;
  const int readings = 500;
  for (int i = 0; i < readings; i++) {
    const Result r =
        oversample64(l, true, [&](uint8_t ocr) { return analog::adcCode((input + offsetLsb(ocr)) * analog::LSB); });
    const double e = r.sum / 64.0 - input;
    err2 += e * e;
  }
  CHECK(std::sqrt(err2 / readings) < 0.1);
}

int main() { return runAllTests(); }
