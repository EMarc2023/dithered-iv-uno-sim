// Unit tests for test/simulations/supply_model.h and test/simulations/battery_model.h.
#include "../simulations/battery_model.h"
#include "../simulations/supply_model.h"

#include <cmath>

#include "check.h"

TEST(supply_idle_case_matches_documented_46_5_ma) {
  // sim_supply case 1: Uno 45 mA + LCD logic 1.5 mA + DS18B20 idle 0.75 uA.
  CHECK_NEAR(supply::boardCurrent(false, false, false) * 1e3, 46.50075, 1e-9);
}

TEST(supply_backlight_adds_20_ma) {
  CHECK_NEAR((supply::boardCurrent(true, false, false) - supply::boardCurrent(false, false, false)) * 1e3, 20.0, 1e-9);
}

TEST(supply_conversion_adds_about_1_ma) {
  const double d = supply::boardCurrent(false, true, false) - supply::boardCurrent(false, false, false);
  CHECK_NEAR(d * 1e3, 1.0 - 0.00075, 1e-9);
}

TEST(supply_bus_low_adds_the_pullup_current) {
  const double d = supply::boardCurrent(false, false, true) - supply::boardCurrent(false, false, false);
  CHECK_NEAR(d * 1e3, 5.0 / 4.7, 1e-9);  // 1.064 mA
}

TEST(supply_all_loads_on_is_the_sum_of_parts) {
  const double all = supply::boardCurrent(true, true, true);
  CHECK_NEAR(all, 45e-3 + 1.5e-3 + 20e-3 + 1e-3 + 5.0 / 4.7e3, 1e-12);
}

TEST(supply_rail_voltage_matches_documented_cases) {
  // Vrail = Vsrc - R * I, documented as 4.9535 V and 4.9335 V.
  CHECK_NEAR(supply::V_SRC - supply::R_SRC * supply::boardCurrent(false, false, false), 4.9535, 1e-4);
  CHECK_NEAR(supply::V_SRC - supply::R_SRC * supply::boardCurrent(true, false, false), 4.9335, 1e-4);
}

// ---- battery ----
namespace {
double avg(double awake, double sleep, double f, bool bl) {
  return battery::averageMa(awake, sleep, f, supply::I_LCD_LOGIC * 1e3, supply::I_LCD_BL * 1e3, bl);
}
}  // namespace

TEST(battery_no_sleep_baseline_is_46_5_and_66_5_ma) {
  CHECK_NEAR(avg(45.0, 30.0, 1.0, false), 46.5, 1e-9);
  CHECK_NEAR(avg(45.0, 30.0, 1.0, true), 66.5, 1e-9);
}

TEST(battery_always_asleep_draws_sleep_plus_lcd) {
  CHECK_NEAR(avg(45.0, 30.0, 0.0, false), 31.5, 1e-9);
  CHECK_NEAR(avg(10.0, 0.006, 0.0, true), 0.006 + 1.5 + 20.0, 1e-9);
}

TEST(battery_average_is_linear_in_duty_cycle) {
  CHECK_NEAR(avg(45.0, 30.0, 0.5, false), 0.5 * 45.0 + 0.5 * 30.0 + 1.5, 1e-9);
  CHECK_NEAR(avg(45.0, 30.0, 0.1, false), 0.1 * 45.0 + 0.9 * 30.0 + 1.5, 1e-9);
}

TEST(battery_hours_is_capacity_over_current) {
  CHECK_NEAR(battery::hours(2000.0, 46.5), 43.0107527, 1e-6);
  CHECK_NEAR(battery::hours(2000.0, 100.0), 20.0, 1e-12);
}

TEST(battery_life_grows_as_the_awake_fraction_shrinks) {
  double prev = battery::hours(2000.0, avg(45.0, 30.0, 1.0, false));
  for (int i = 99; i >= 1; i--) {
    const double h = battery::hours(2000.0, avg(45.0, 30.0, i / 100.0, false));
    CHECK(h > prev);
    prev = h;
  }
}

TEST(battery_backlight_always_shortens_life) {
  for (int i = 1; i <= 100; i += 7) {
    const double f = i / 100.0;
    CHECK(battery::hours(2000.0, avg(10.0, 0.006, f, true)) < battery::hours(2000.0, avg(10.0, 0.006, f, false)));
  }
}

int main() { return runAllTests(); }
