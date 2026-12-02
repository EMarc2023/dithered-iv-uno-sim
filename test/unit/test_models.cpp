// Unit tests for test/simulations/models.h: series RLC supply rail and lumped RC thermal chain (RK4).
#include "../simulations/models.h"

#include <cmath>

#include "check.h"

// ---- Thermal chain ----
TEST(chain_total_resistance_and_elmore_time_constant) {
  CHECK_NEAR(chain_Rtot(BARE_TO92), 200.0, 1e-12);
  CHECK_NEAR(chain_elmore(BARE_TO92), 0.005 * 200 + 0.1 * 180, 1e-12);  // 19.0 s
  CHECK_NEAR(chain_Rtot(PROBE), 156.0, 1e-12);
  CHECK_NEAR(chain_elmore(PROBE), 0.005 * 156 + 0.1 * 136 + 0.7 * 106, 1e-12);
}

TEST(single_rc_reaches_63_percent_at_one_time_constant) {
  const Chain one = {1, {0.1, 0, 0}, {180, 0, 0}};  // tau = R * C = 18 s
  double t[3] = {0, 0, 0};
  const double dt = 5e-3;
  for (int k = 0; k < static_cast<int>(18.0 / dt); k++) chain_rk4(one, t, 1.0, 0, dt);
  CHECK_NEAR(t[0], 1.0 - std::exp(-1.0), 1e-6);
}

TEST(chain_self_heating_settles_at_power_times_total_resistance) {
  double t[3] = {20, 20, 20};
  const double dt = 10e-3;
  for (int k = 0; k < 60000; k++) chain_rk4(BARE_TO92, t, 20.0, 5e-3, dt);  // 600 s, 5 mW
  CHECK_NEAR(t[0] - 20.0, 5e-3 * 200.0, 1e-3);                              // 1.0 C
}

TEST(chain_follows_the_air_with_no_power) {
  double t[3] = {20, 20, 20};
  for (int k = 0; k < 100000; k++) chain_rk4(PROBE, t, 30.0, 0, 10e-3);  // 1000 s
  CHECK_NEAR(t[0], 30.0, 0.05);
  CHECK(t[0] < 30.0);  // approaches from below, never overshoots
}

TEST(chain_with_no_power_and_equal_temperatures_stays_put) {
  double t[3] = {25, 25, 25};
  for (int k = 0; k < 1000; k++) chain_rk4(PROBE, t, 25.0, 0, 10e-3);
  for (const double x : t) CHECK_NEAR(x, 25.0, 1e-12);
}

TEST(probe_responds_more_slowly_than_the_bare_package) {
  double bare[3] = {20, 20, 20};
  double probe[3] = {20, 20, 20};
  for (int k = 0; k < 6000; k++) {  // 60 s after a step to 30 C
    chain_rk4(BARE_TO92, bare, 30.0, 0, 10e-3);
    chain_rk4(PROBE, probe, 30.0, 0, 10e-3);
  }
  CHECK(bare[0] > probe[0]);
}

// ---- Rail ----
namespace {
// Run the rail from rest with a constant load for t_end seconds and return the final node voltage.
double settle(const Rail &r, const Load &ld, double tEnd, double dt) {
  double s[2] = {0, 0};
  const int n = static_cast<int>(tEnd / dt);
  for (int k = 0; k < n; k++) rail_rk4(r, s, ld, r.Vs, dt);
  return node_v(r, s, ld);
}
}  // namespace

TEST(rail_dc_value_with_constant_current_load_is_vs_minus_r_i) {
  const Rail r;
  Load ld;
  ld.Ia = 0.0465;
  CHECK_NEAR(settle(r, ld, 1e-3, 20e-9), 5.0 - 1.0 * 0.0465, 1e-4);
}

TEST(rail_dc_value_with_resistive_load_is_a_divider) {
  const Rail r;
  Load ld;
  ld.G = 1.0 / 4.7e3;
  CHECK_NEAR(settle(r, ld, 1e-3, 20e-9), 5.0 / (1.0 + r.R * ld.G), 1e-4);
}

TEST(rail_no_load_settles_at_the_source_voltage) { CHECK_NEAR(settle(Rail{}, Load{}, 1e-3, 20e-9), 5.0, 1e-4); }

TEST(rail_no_load_overshoot_matches_the_underdamped_formula) {
  const Rail r;
  const double rt = r.R + r.esr;
  const double zeta = rt / 2 * std::sqrt(r.C / r.L);
  const double analytic = std::exp(-M_PI * zeta / std::sqrt(1 - zeta * zeta));  // 15.53 %
  double s[2] = {0, 0};
  double peak = 0;
  const Load none;
  for (int k = 0; k < 5000; k++) {  // 100 us at 20 ns
    rail_rk4(r, s, none, r.Vs, 20e-9);
    peak = std::fmax(peak, node_v(r, s, none));
  }
  CHECK_NEAR(peak / r.Vs - 1.0, analytic, 0.002);
}

TEST(rail_first_peak_occurs_near_pi_over_damped_frequency) {
  // Analytic peak time pi / wd = 36.52 us for the capacitor voltage. The node voltage includes the ESR drop,
  // so the simulated peak comes slightly earlier (36.3 us); 1 % covers that.
  const Rail r;
  const double w0 = 1 / std::sqrt(r.L * r.C);
  const double zeta = (r.R + r.esr) / 2 * std::sqrt(r.C / r.L);
  const double analytic = M_PI / (w0 * std::sqrt(1 - zeta * zeta));
  double s[2] = {0, 0};
  const Load none;
  double peak = 0;
  double tPeak = 0;
  for (int k = 0; k < 5000; k++) {
    rail_rk4(r, s, none, r.Vs, 20e-9);
    const double v = node_v(r, s, none);
    if (v > peak) {
      peak = v;
      tPeak = (k + 1) * 20e-9;
    }
  }
  CHECK_NEAR(tPeak, analytic, 0.01 * analytic);
}

TEST(rail_node_voltage_formula_includes_esr_drop) {
  const Rail r;
  const double s[2] = {0.01, 4.9};  // iL = 10 mA, vc = 4.9 V
  Load ld;
  ld.Ia = 0.01;
  CHECK_NEAR(node_v(r, s, ld), 4.9, 1e-12);  // iL - Ia = 0, so no ESR drop
  ld.Ia = 0.0;
  CHECK_NEAR(node_v(r, s, ld), 4.9 + r.esr * 0.01, 1e-12);
}

TEST(larger_capacitor_gives_a_smaller_load_step_dip) {
  Rail small;
  Rail big;
  small.C = 100e-9;
  big.C = 100e-6;
  double dip[2];
  const Rail rails[2] = {small, big};
  for (int i = 0; i < 2; i++) {
    const Rail &r = rails[i];
    double s[2] = {0.0465, 5.0 - 0.0465};
    Load before;
    before.Ia = 0.0465;
    const double v0 = node_v(r, s, before);
    Load after;
    after.Ia = 0.0665;
    double worst = 0;
    for (int k = 0; k < 20000; k++) {
      rail_rk4(r, s, after, r.Vs, 10e-9);
      worst = std::fmax(worst, v0 - node_v(r, s, after));
    }
    dip[i] = worst;
  }
  CHECK(dip[0] > 0.0);
  CHECK(dip[1] < dip[0]);
}

int main() { return runAllTests(); }
