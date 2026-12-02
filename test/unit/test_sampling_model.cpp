// Unit tests for test/simulations/sampling_model.h (polling vs Timer1-flag sampling on a fake clock).
#include "../simulations/sampling_model.h"

#include <cmath>
#include <vector>

#include "check.h"

namespace {
sampling::Params defaults() { return sampling::Params{}; }
}  // namespace

TEST(passes_start_at_zero_and_advance_by_the_pass_time) {
  sampling::Params p = defaults();
  sampling::Passes passes(p);
  CHECK_NEAR(passes.next(), 0.0, 0.0);
  double prev = 0.0;
  for (int i = 0; i < 1000; i++) {
    const double s = passes.next();
    CHECK(s - prev >= p.pass_min_ms - 1e-12);
    CHECK(s - prev <= p.pass_max_ms + 1e-12);
    prev = s;
  }
}

TEST(passes_are_reproducible_for_a_seed) {
  sampling::Params p = defaults();
  sampling::Passes a(p);
  sampling::Passes b(p);
  for (int i = 0; i < 100; i++) CHECK(a.next() == b.next());
}

TEST(polling_returns_the_requested_number_of_increasing_samples) {
  const sampling::Params p = defaults();
  const std::vector<double> t = sampling::runPolling(p);
  CHECK(static_cast<int>(t.size()) == p.n_samples);
  for (size_t i = 1; i < t.size(); i++) CHECK(t[i] > t[i - 1]);
}

TEST(polling_interval_is_never_shorter_than_the_nominal_less_one_ms) {
  const sampling::Params p = defaults();
  const std::vector<double> t = sampling::runPolling(p);
  for (size_t i = 1; i < t.size(); i++) CHECK(t[i] - t[i - 1] > static_cast<double>(p.interval_ms) - 1.0);
}

TEST(polling_drifts_late_by_more_than_the_interrupt_method) {
  const sampling::Params p = defaults();
  const std::vector<double> tp = sampling::runPolling(p);
  const std::vector<double> ti = sampling::runInterrupt(p);
  const double n = static_cast<double>(p.n_samples - 1);
  const double driftPoll = tp.back() - tp.front() - n * static_cast<double>(p.interval_ms);
  const double driftInt = ti.back() - ti.front() - n * static_cast<double>(p.interval_ms);
  CHECK(driftPoll > 1000.0);                    // grows with every sample
  CHECK(std::fabs(driftInt) <= p.pass_max_ms);  // latency only, no accumulation
}

TEST(interrupt_reading_k_follows_its_tick_by_less_than_one_pass) {
  const sampling::Params p = defaults();
  const std::vector<double> t = sampling::runInterrupt(p);
  CHECK(static_cast<int>(t.size()) == p.n_samples);
  for (size_t k = 0; k < t.size(); k++) {
    const double latency = t[k] - static_cast<double>(p.interval_ms) * static_cast<double>(k + 1);
    CHECK(latency >= 0.0);
    CHECK(latency < p.pass_max_ms);
  }
}

TEST(polling_mean_interval_matches_the_renewal_estimate) {
  // Expected excess over the interval: E[d^2] / (2 E[d]) for a uniform pass time d, minus 0.5 ms for truncation.
  const sampling::Params p = defaults();
  const double lo = p.pass_min_ms;
  const double hi = p.pass_max_ms;
  const double resid = (lo * lo + lo * hi + hi * hi) / 3 / (lo + hi);
  const std::vector<double> t = sampling::runPolling(p);
  const double mean = (t.back() - t.front()) / static_cast<double>(t.size() - 1);
  CHECK_NEAR(mean, static_cast<double>(p.interval_ms) + resid - 0.5, 0.5);
}

TEST(different_seed_gives_different_samples) {
  sampling::Params a = defaults();
  sampling::Params b = defaults();
  b.seed = 99;
  CHECK(sampling::runPolling(a).back() != sampling::runPolling(b).back());
}

TEST(stats_of_a_known_vector) {
  const sampling::Stats s = sampling::stats({1.0, 2.0, 3.0, 4.0});
  CHECK_NEAR(s.mean, 2.5, 1e-12);
  CHECK_NEAR(s.sd, std::sqrt(5.0 / 3.0), 1e-12);  // sample standard deviation
  CHECK_NEAR(s.mn, 1.0, 0.0);
  CHECK_NEAR(s.mx, 4.0, 0.0);
}

TEST(stats_of_a_constant_vector_has_zero_spread) {
  const sampling::Stats s = sampling::stats({7.0, 7.0, 7.0});
  CHECK_NEAR(s.mean, 7.0, 1e-12);
  CHECK_NEAR(s.sd, 0.0, 1e-12);
}

int main() { return runAllTests(); }
