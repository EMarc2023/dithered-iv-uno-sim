// C++ reference for the AVR routine adc_oversample64 (adc_oversample.S): 64-sample ADC oversampling with a
// triangular dither made from a 16-bit LFSR. The assembly must produce exactly the same dither values (the
// OCR0A sequence) and the same sum as this reference, given the same ADC codes.
#pragma once
#include <array>
#include <cstdint>

namespace adc_ref {

inline constexpr unsigned N_SAMPLES = 64;
inline constexpr uint16_t LFSR_SEED = 0xACE1;
inline constexpr uint16_t LFSR_TAPS = 0xB400;       // x^16 + x^14 + x^13 + x^11 + 1, period 65535
inline constexpr uint8_t OCR_CENTER = 128;          // OCR0A value for zero dither
inline constexpr double OCR_UNITS_PER_LSB = 128.0;  // 128 OCR0A steps = 1 LSB at the ADC input (analog gain assumption)

// 16-bit Galois LFSR. The assembly keeps the state in r21:r20 and advances it 8 steps per random byte, so that
// successive bytes are not simply shifted copies of each other.
class Lfsr {
 public:
  explicit Lfsr(uint16_t seed = LFSR_SEED) : state_(seed) {}
  void step() {
    const bool out = (state_ % 2U) != 0U;
    state_ = static_cast<uint16_t>(state_ / 2U);
    if (out) state_ = static_cast<uint16_t>(state_ ^ LFSR_TAPS);
  }
  // Advance 8 steps and return a uniform 7-bit value, 0..127 (the low byte of the state without its top bit).
  uint8_t next7() {
    for (unsigned i = 0; i < 8; i++) step();
    return static_cast<uint8_t>(state_ % 128U);
  }
  uint16_t state() const { return state_; }

 private:
  uint16_t state_;
};

// OCR0A value for one dithered sample: the sum of two uniform values, each spanning 1 LSB, centered on 128.
//   OCR0A = 129 + (b1 - 64) + (b2 - 64) = b1 + b2 + 1, in 1..255, mean 128, triangular distribution.
inline uint8_t ditherOcr(Lfsr &lfsr) {
  const unsigned b1 = lfsr.next7();
  const unsigned b2 = lfsr.next7();
  return static_cast<uint8_t>(b1 + b2 + 1U);
}

// Dither offset at the ADC input, in LSB, for an OCR0A value.
inline double offsetLsb(uint8_t ocr) {
  return (static_cast<int>(ocr) - static_cast<int>(OCR_CENTER)) / OCR_UNITS_PER_LSB;
}

struct Result {
  uint16_t sum = 0;                      // sum of the 64 ADC codes (average times 64)
  std::array<uint8_t, N_SAMPLES> ocr{};  // OCR0A value used for each sample
};

// One 64-sample reading. adc(ocr) returns the ADC code produced when OCR0A holds `ocr`.
template <class AdcFn>
Result oversample64(Lfsr &lfsr, bool dither, AdcFn adc) {
  Result r;
  for (unsigned i = 0; i < N_SAMPLES; i++) {
    const uint8_t ocr = dither ? ditherOcr(lfsr) : OCR_CENTER;
    r.ocr[i] = ocr;
    r.sum = static_cast<uint16_t>(r.sum + adc(ocr));
  }
  return r;
}

}  // namespace adc_ref
