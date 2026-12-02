// Unit tests for test/simulations/analog_models.h: ADC, NTC divider, TMP36/LM35, DS18B20 quantization, dither.
#include "../simulations/analog_models.h"

#include <cmath>

#include "check.h"

using namespace analog;

// ---- ADC ----
TEST(adc_endpoints_and_midscale) {
  CHECK(adcCode(0.0) == 0);
  CHECK(adcCode(2.5) == 512);
  CHECK(adcCode(5.0) == 1023);  // 1024 clamps to the top code
}

TEST(adc_clamps_out_of_range_input) {
  CHECK(adcCode(-1.0) == 0);
  CHECK(adcCode(7.0) == 1023);
}

TEST(adc_rounds_to_nearest_code) {
  CHECK(adcCode(0.49 * LSB) == 0);
  CHECK(adcCode(0.51 * LSB) == 1);
  CHECK(adcCode(100.4 * LSB) == 100);
  CHECK(adcCode(100.6 * LSB) == 101);
}

TEST(adc_lsb_is_4_883_mv) { CHECK_NEAR(LSB * 1e3, 4.8828125, 1e-9); }

TEST(adc_is_monotonic) {
  int prev = adcCode(0.0);
  for (int i = 1; i <= 5000; i++) {
    const int c = adcCode(i * 0.001);
    CHECK(c >= prev);
    prev = c;
  }
}

// ---- NTC divider ----
TEST(ntc_resistance_is_r25_at_25c) { CHECK_NEAR(ntcResistance(25.0), NTC_R25, 1e-6); }

TEST(ntc_resistance_reference_points) {
  CHECK_NEAR(ntcResistance(0.0), 33620.6, 0.1);
  CHECK_NEAR(ntcResistance(50.0), 3588.2, 0.1);
}

TEST(ntc_resistance_falls_as_temperature_rises) {
  double prev = ntcResistance(-40.0);
  for (int t = -39; t <= 125; t++) {
    const double r = ntcResistance(t);
    CHECK(r < prev);
    prev = r;
  }
}

TEST(ntc_divider_at_25c_is_half_scale) {
  CHECK_NEAR(ntcDividerVoltage(25.0), 2.5, 1e-9);
  CHECK_NEAR(ntcDividerCurrent(25.0) * 1e6, 250.0, 1e-6);
}

TEST(ntc_divider_voltage_rises_with_temperature_and_stays_in_range) {
  double prev = ntcDividerVoltage(-40.0);
  for (int t = -39; t <= 125; t++) {
    const double v = ntcDividerVoltage(t);
    CHECK(v > prev);
    CHECK(v > 0.0 && v < VREF);
    prev = v;
  }
}

TEST(ntc_current_equals_voltage_over_fixed_resistor) {
  for (int t = -10; t <= 50; t += 10) CHECK_NEAR(ntcDividerCurrent(t), ntcDividerVoltage(t) / R_FIXED, 1e-12);
}

TEST(ntc_temperature_inverts_resistance) {
  for (int t = -40; t <= 125; t += 5) CHECK_NEAR(ntcTemperature(ntcResistance(t)), t, 1e-9);
}

TEST(ntc_temperature_from_code_midscale_is_25c) { CHECK_NEAR(ntcTemperatureFromCode(512), 25.0, 1e-9); }

TEST(ntc_temperature_from_counts_agrees_with_from_code_for_every_code) {
  for (int n = 1; n <= 1022; n++) CHECK_NEAR(ntcTemperatureFromCounts(n), ntcTemperatureFromCode(n), 1e-12);
}

TEST(ntc_temperature_from_counts_is_the_exact_inverse_of_the_divider) {
  for (int t = -10; t <= 120; t += 5) CHECK_NEAR(ntcTemperatureFromCounts(ntcDividerVoltage(t) / LSB), t, 1e-9);
}

TEST(ntc_temperature_from_counts_rises_with_counts_in_steps_finer_than_one_code) {
  // Higher divider voltage means a lower NTC resistance, which means a higher temperature.
  CHECK(ntcTemperatureFromCounts(512.5) > ntcTemperatureFromCounts(512.0));
  const double half = ntcTemperatureFromCounts(512.5) - ntcTemperatureFromCounts(512.0);
  CHECK(half > 0.0 && half < 0.05);
}

TEST(ntc_round_trip_through_adc_is_within_a_tenth_of_a_degree_from_0_to_50c) {
  for (int h = 0; h <= 100; h++) {
    const double t = h * 0.5;
    const double back = ntcTemperatureFromCode(adcCode(ntcDividerVoltage(t)));
    CHECK_NEAR(back, t, 0.1);
  }
}

TEST(ntc_round_trip_error_in_documented_range_stays_below_0_07c) {
  // README: quantization error stays within about 0.06 C from -10 to 50 C.
  for (int h = -20; h <= 100; h++) {
    const double t = h * 0.5;
    CHECK_NEAR(ntcTemperatureFromCode(adcCode(ntcDividerVoltage(t))), t, 0.07);
  }
}

// ---- TMP36 / LM35 ----
TEST(tmp36_and_lm35_voltages) {
  CHECK_NEAR(tmp36Voltage(25.0), 0.75, 1e-12);
  CHECK_NEAR(tmp36Voltage(0.0), 0.5, 1e-12);
  CHECK_NEAR(lm35Voltage(25.0), 0.25, 1e-12);
  CHECK_NEAR(lm35Voltage(0.0), 0.0, 1e-12);
}

TEST(tmp36_one_count_is_0_488c) {
  CHECK_NEAR(tmp36Temperature(1, VREF) - tmp36Temperature(0, VREF), 0.48828125, 1e-9);
  CHECK_NEAR(lm35Temperature(1, VREF), 0.48828125, 1e-9);
}

TEST(tmp36_round_trip_within_one_count) {
  for (int t = -10; t <= 50; t++) {
    const double back = tmp36Temperature(adcCode(tmp36Voltage(t)), VREF);
    CHECK_NEAR(back, t, 0.25);  // half a count
  }
}

TEST(tmp36_reading_rises_when_reference_is_lower_than_assumed) {
  // An absolute-output sensor read against a drooping reference gives a higher count and so a higher reading.
  const double ratio = tmp36Voltage(25.0) / 4.95;
  CHECK(tmp36Temperature(ratio * 1024.0, 5.0) > 25.0);
}

TEST(lm35_cannot_read_negative_on_a_single_supply) {
  CHECK_NEAR(lm35Temperature(adcCode(lm35Voltage(-10.0)), VREF), 0.0, 1e-12);
}

// ---- DS18B20 quantization ----
TEST(ds18b20_quantizes_to_sixteenths) {
  CHECK_NEAR(ds18b20Quantize(25.03), 25.0, 1e-12);
  CHECK_NEAR(ds18b20Quantize(25.04), 25.0625, 1e-12);
  CHECK_NEAR(ds18b20Quantize(-5.5), -5.5, 1e-12);
}

TEST(ds18b20_quantize_is_idempotent_and_bounded) {
  for (int i = -500; i <= 1250; i++) {
    const double t = i * 0.0371;
    const double q = ds18b20Quantize(t);
    CHECK(std::fabs(q - t) <= DS18B20_STEP_C / 2 + 1e-12);
    CHECK_NEAR(ds18b20Quantize(q), q, 1e-12);
  }
}

// ---- Dither ----
TEST(dither_is_reproducible_for_the_same_seed) {
  Dither a(12345);
  Dither b(12345);
  for (int i = 0; i < 100; i++) CHECK(a.tpdf() == b.tpdf());
}

TEST(dither_differs_for_different_seeds) {
  Dither a(1);
  Dither b(2);
  int same = 0;
  for (int i = 0; i < 100; i++) same += a.tpdf() == b.tpdf() ? 1 : 0;
  CHECK(same < 5);
}

TEST(dither_is_bounded_zero_mean_with_rms_0_408) {
  Dither d(12345);
  const int n = 200000;
  double sum = 0;
  double sum2 = 0;
  int inner = 0;
  for (int i = 0; i < n; i++) {
    const double x = d.tpdf();
    CHECK(x >= -1.0 && x <= 1.0);
    sum += x;
    sum2 += x * x;
    if (std::fabs(x) < 0.5) inner++;
  }
  CHECK_NEAR(sum / n, 0.0, 0.005);
  CHECK_NEAR(std::sqrt(sum2 / n), 0.408, 0.005);           // 1/sqrt(6)
  CHECK_NEAR(static_cast<double>(inner) / n, 0.75, 0.01);  // triangular: P(|x| < 0.5) = 0.75
}

TEST(dithered_average_recovers_a_value_between_codes) {
  // Input at 100.3 LSB. Without dither every sample reads 100 (error 0.3 LSB); with dither the mean follows it.
  const double ratio = 100.3 / 1024.0;
  Dither d(12345);
  CHECK_NEAR(ditheredAverageCounts(ratio, 20000, d), 100.3, 0.02);
}

TEST(dithered_average_beats_plain_rounding_across_the_step) {
  Dither d(12345);
  double worstDither = 0;
  double worstPlain = 0;
  for (int i = 0; i <= 40; i++) {
    const double counts = 300.0 + i * 0.025;  // 1 LSB sweep in 0.025 LSB steps
    worstDither = std::fmax(worstDither, std::fabs(ditheredAverageCounts(counts / 1024.0, 4096, d) - counts));
    worstPlain = std::fmax(worstPlain, std::fabs(std::round(counts) - counts));
  }
  CHECK(worstPlain > 0.45);
  CHECK(worstDither < 0.1);
}

TEST(dithered_average_clamps_at_the_rails) {
  Dither d(12345);
  const double lo = ditheredAverageCounts(0.0, 1000, d);
  const double hi = ditheredAverageCounts(1.0, 1000, d);
  CHECK(lo >= 0.0 && lo < 0.5);
  CHECK(hi <= 1023.0 && hi > 1022.0);
}

int main() { return runAllTests(); }
