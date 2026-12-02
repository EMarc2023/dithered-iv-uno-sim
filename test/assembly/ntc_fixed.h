// C++ reference for the AVR routine ntc_lookup (ntc_lookup.S): NTC temperature from a 10-bit ADC code using a
// table and linear interpolation, in integers only. The assembly must return exactly the same value for every
// code. Result units are 1/16 C (the DS18B20 12-bit format).
#pragma once
#include <cstdint>

#include "ntc_table.h"

namespace ntc_fixed {

inline constexpr int16_t OUT_OF_RANGE = INT16_MIN;  // returned for codes outside the supported range
inline constexpr int SPACING = ntc_table::SPACING;

// Temperature in 1/16 C for an ADC code, or OUT_OF_RANGE.
//   node  = code / SPACING, frac = code % SPACING
//   delta = TABLE[node + 1] - TABLE[node]                          (indices relative to FIRST_NODE)
//   T     = TABLE[node] + (delta * frac + SPACING / 2) / SPACING            (rounds half up)
// delta is never negative: the generator rejects a table that does not rise with the code, so the plain
// (truncating) division below equals the assembly's logical shift right.
inline int16_t temperature(uint16_t code) {
  if (code < ntc_table::CODE_MIN || code > ntc_table::CODE_MAX) return OUT_OF_RANGE;
  const int node = code / SPACING - ntc_table::FIRST_NODE;
  const int frac = code % SPACING;
  const int t0 = ntc_table::TABLE[node];
  const int delta = ntc_table::TABLE[node + 1] - t0;
  const int product = static_cast<int16_t>(delta * frac);  // the assembly keeps 16 bits; the generator checks it fits
  const int rounded = static_cast<int16_t>(product + SPACING / 2);
  return static_cast<int16_t>(t0 + rounded / SPACING);
}

}  // namespace ntc_fixed
