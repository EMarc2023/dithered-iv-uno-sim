// Unit tests for test/assembly/ntc_fixed.h (integer NTC lookup, the reference for the AVR routine) and for the
// generated table it uses.
#include "../assembly/ntc_fixed.h"

#include <cmath>

#include "../simulations/analog_models.h"
#include "check.h"

using ntc_fixed::OUT_OF_RANGE;
using ntc_fixed::temperature;

namespace {
double modelC(int code) { return analog::ntcTemperatureFromCode(code); }
double fixedC(int code) { return temperature(static_cast<uint16_t>(code)) / 16.0; }
}  // namespace

// ---- Table ----
TEST(table_nodes_equal_the_rounded_model_values) {
  for (size_t k = 0; k < ntc_table::ENTRIES; k++) {
    const int code = static_cast<int>(k + ntc_table::FIRST_NODE) * ntc_fixed::SPACING;
    CHECK(ntc_table::TABLE[k] == std::lround(16.0 * modelC(code)));
  }
}

TEST(table_is_strictly_increasing) {
  for (size_t k = 1; k < ntc_table::ENTRIES; k++) CHECK(ntc_table::TABLE[k] > ntc_table::TABLE[k - 1]);
}

TEST(table_covers_the_supported_codes_with_a_node_above_the_top_code) {
  const int firstCode = ntc_table::FIRST_NODE * ntc_fixed::SPACING;
  const int lastCode = (ntc_table::FIRST_NODE + static_cast<int>(ntc_table::ENTRIES) - 1) * ntc_fixed::SPACING;
  CHECK(firstCode <= ntc_table::CODE_MIN);
  CHECK(lastCode > ntc_table::CODE_MAX);
  CHECK(lastCode <= 1023);
}

TEST(supported_range_is_minus_40_to_125_c) {
  CHECK(ntc_table::CODE_MIN == analog::adcCode(analog::ntcDividerVoltage(-40.0)));
  CHECK(ntc_table::CODE_MAX == analog::adcCode(analog::ntcDividerVoltage(125.0)));
}

TEST(largest_table_step_keeps_the_16_bit_interpolation_safe) {
  int maxDelta = 0;
  for (size_t k = 1; k < ntc_table::ENTRIES; k++)
    maxDelta = std::max(maxDelta, ntc_table::TABLE[k] - ntc_table::TABLE[k - 1]);
  CHECK(maxDelta * (ntc_fixed::SPACING - 1) + ntc_fixed::SPACING / 2 <= INT16_MAX);
}

// ---- Lookup ----
TEST(midscale_code_is_25_c) { CHECK(temperature(512) == 400); }

TEST(codes_outside_the_range_are_rejected) {
  CHECK(temperature(0) == OUT_OF_RANGE);
  CHECK(temperature(ntc_table::CODE_MIN - 1) == OUT_OF_RANGE);
  CHECK(temperature(ntc_table::CODE_MAX + 1) == OUT_OF_RANGE);
  CHECK(temperature(1023) == OUT_OF_RANGE);
}

TEST(range_edges_are_accepted) {
  CHECK(temperature(ntc_table::CODE_MIN) != OUT_OF_RANGE);
  CHECK(temperature(ntc_table::CODE_MAX) != OUT_OF_RANGE);
}

TEST(node_codes_return_the_table_value_exactly) {
  for (size_t k = 0; k + 1 < ntc_table::ENTRIES; k++) {
    const int code = static_cast<int>(k + ntc_table::FIRST_NODE) * ntc_fixed::SPACING;
    if (code < ntc_table::CODE_MIN || code > ntc_table::CODE_MAX) continue;
    CHECK(temperature(static_cast<uint16_t>(code)) == ntc_table::TABLE[k]);
  }
}

TEST(result_is_monotonic_in_code) {
  int16_t prev = temperature(ntc_table::CODE_MIN);
  for (int c = ntc_table::CODE_MIN + 1; c <= ntc_table::CODE_MAX; c++) {
    const int16_t t = temperature(static_cast<uint16_t>(c));
    CHECK(t >= prev);
    prev = t;
  }
}

TEST(interpolation_rounds_half_up) {
  // Between two nodes, frac = 8 halfway: result = t0 + round(delta / 2) with ties rounding up (towards +infinity).
  const int node = 20;  // any interior node
  const int code = (node + ntc_table::FIRST_NODE) * ntc_fixed::SPACING + 8;
  const int k = node;
  const int delta = ntc_table::TABLE[k + 1] - ntc_table::TABLE[k];
  const int expected = ntc_table::TABLE[k] + static_cast<int>(std::floor(delta / 2.0 + 0.5));
  CHECK(temperature(static_cast<uint16_t>(code)) == expected);
}

TEST(matches_an_independent_float_interpolation_within_one_unit) {
  for (int c = ntc_table::CODE_MIN; c <= ntc_table::CODE_MAX; c++) {
    const int node = c / ntc_fixed::SPACING - ntc_table::FIRST_NODE;
    const double frac = (c % ntc_fixed::SPACING) / static_cast<double>(ntc_fixed::SPACING);
    const double exact = ntc_table::TABLE[node] + (ntc_table::TABLE[node + 1] - ntc_table::TABLE[node]) * frac;
    CHECK_NEAR(temperature(static_cast<uint16_t>(c)), exact, 0.5 + 1e-9);
  }
}

// ---- Accuracy against the floating point model ----
TEST(error_in_the_documented_range_is_below_0_07_c) {
  // README range -10 to 50 C is codes 150..754.
  for (int c = 150; c <= 754; c++) CHECK_NEAR(fixedC(c), modelC(c), 0.07);
}

TEST(error_from_minus_20_to_85_c_is_below_0_16_c) {
  for (int c = 89; c <= 924; c++) CHECK_NEAR(fixedC(c), modelC(c), 0.16);
}

TEST(error_over_the_full_range_is_below_1_1_c_where_one_adc_code_is_over_one_degree) {
  for (int c = ntc_table::CODE_MIN; c <= ntc_table::CODE_MAX; c++) CHECK_NEAR(fixedC(c), modelC(c), 1.1);
  CHECK(modelC(989) - modelC(988) > 1.1);  // at the hot end the ADC step itself is larger than the table error
}

TEST(round_trip_from_temperature_through_the_adc_is_within_one_adc_step) {
  for (int t = -10; t <= 50; t++) {
    const int code = analog::adcCode(analog::ntcDividerVoltage(t));
    CHECK_NEAR(fixedC(code), t, 0.25);
  }
}

int main() { return runAllTests(); }
