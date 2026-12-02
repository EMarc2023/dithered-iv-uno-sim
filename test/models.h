// Shared ODE models for the transient sims. All parameters are assumptions (estimates, not measurements).
// Integrator: classic fixed-step RK4. Rail model is a 2-state series RLC; thermal model is a lumped RC chain.
#pragma once
#include <cmath>
#include <cstdio>
#include <filesystem>

// ---- Supply rail: source Vs -- R -- L -- node(+C with ESR) -- load -------------------------------
// States: s[0] = inductor current iL (A), s[1] = capacitor voltage vc (V).
struct Rail {
  double Vs = 5.0;    // V, source (USB 5 V)
  double R = 1.0;     // ohm, cable 0.25 + polyfuse 0.75 (same 1 ohm total as sim_supply.cpp)
  double L = 10e-6;   // H, cable + ferrite/polyfuse leads, assumed
  double C = 10e-6;   // F, total bulk capacitance at the board
  double esr = 0.02;  // ohm, capacitor ESR
};
// Load: constant-current part Ia plus a conductance G (the 4.7k pull-up when the bus is low).
struct Load {
  double Ia = 0, G = 0;
};

inline double node_v(const Rail &r, const double s[2], const Load &ld) {
  return (s[1] + r.esr * (s[0] - ld.Ia)) / (1.0 + r.esr * ld.G);  // solves v = vc + esr*(iL - Ia - G*v)
}
inline void rail_deriv(const Rail &r, const double s[2], const Load &ld, double vsrc, double d[2]) {
  double v = node_v(r, s, ld);
  d[0] = (vsrc - r.R * s[0] - v) / r.L;
  d[1] = (s[0] - ld.Ia - ld.G * v) / r.C;
}
inline void rail_rk4(const Rail &r, double s[2], const Load &ld, double vsrc, double dt) {
  double k1[2], k2[2], k3[2], k4[2], t[2];
  rail_deriv(r, s, ld, vsrc, k1);
  for (int i = 0; i < 2; i++) t[i] = s[i] + 0.5 * dt * k1[i];
  rail_deriv(r, t, ld, vsrc, k2);
  for (int i = 0; i < 2; i++) t[i] = s[i] + 0.5 * dt * k2[i];
  rail_deriv(r, t, ld, vsrc, k3);
  for (int i = 0; i < 2; i++) t[i] = s[i] + dt * k3[i];
  rail_deriv(r, t, ld, vsrc, k4);
  for (int i = 0; i < 2; i++) s[i] += dt / 6.0 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]);
}

// ---- Thermal chain: node 0 = die, ... , last node couples to air through R[n-1] ---------------
// C[i] in J/K, R[i] in K/W between node i and node i+1 (node n = air). Power P (W) heats node 0.
struct Chain {
  int n;
  double C[3], R[3];
};
inline void chain_deriv(const Chain &c, const double T[3], double Tair, double P, double d[3]) {
  for (int i = 0; i < c.n; i++) {
    double to_right = ((i + 1 < c.n ? T[i + 1] : Tair) - T[i]) / c.R[i];
    double from_left = i > 0 ? (T[i - 1] - T[i]) / c.R[i - 1] : 0.0;
    d[i] = (to_right + from_left + (i == 0 ? P : 0.0)) / c.C[i];
  }
}
inline void chain_rk4(const Chain &c, double T[3], double Tair, double P, double dt) {
  double k1[3], k2[3], k3[3], k4[3], t[3];
  chain_deriv(c, T, Tair, P, k1);
  for (int i = 0; i < c.n; i++) t[i] = T[i] + 0.5 * dt * k1[i];
  chain_deriv(c, t, Tair, P, k2);
  for (int i = 0; i < c.n; i++) t[i] = T[i] + 0.5 * dt * k2[i];
  chain_deriv(c, t, Tair, P, k3);
  for (int i = 0; i < c.n; i++) t[i] = T[i] + dt * k3[i];
  chain_deriv(c, t, Tair, P, k4);
  for (int i = 0; i < c.n; i++) T[i] += dt / 6.0 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]);
}
// Total thermal resistance die -> air, and Elmore time constant sum_i C_i * (resistance from node i to air).
inline double chain_Rtot(const Chain &c) {
  double r = 0;
  for (int i = 0; i < c.n; i++) r += c.R[i];
  return r;
}
inline double chain_elmore(const Chain &c) {
  double tau = 0;
  for (int i = 0; i < c.n; i++) {
    double r = 0;
    for (int j = i; j < c.n; j++) r += c.R[j];
    tau += c.C[i] * r;
  }
  return tau;
}
// Assumed sensor packages (same values in sim_thermal.cpp and sim_coupled.cpp).
// Bare TO-92: die 0.005 J/K, epoxy body + leads 0.1 J/K; die->body 20 K/W, body->still air 180 K/W (200 K/W total).
const Chain BARE_TO92 = {2, {0.005, 0.1, 0}, {20, 180, 0}};
// Waterproof probe: adds a 6 mm x 50 mm stainless sheath (0.7 J/K, 106 K/W to still air, h ~ 10 W/m2K), potting 30 K/W.
const Chain PROBE = {3, {0.005, 0.1, 0.7}, {20, 30, 106}};
