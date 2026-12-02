// simavr harness for adc_oversample.S: runs the 64-sample dithered ADC reading on a simulated ATmega328P and checks
// it against the C++ reference (adc_oversample_ref.h) and against the dither claims in the top-level README.
//
//   Build: g++ -std=c++17 -Wall -Wextra -I. -o adc_harness adc_harness.cpp -lsimavr
//   Run:   ./adc_harness path/to/adc.elf
//
// The analog side is a model, not hardware. At the start of every ADC conversion the harness reads OCR0A (the dither
// PWM duty), adds the dither offset to the sensor voltage, converts with the project's ADC model
// (analog::adcCode: round to nearest, 1024 steps), and feeds simavr a millivolt value that makes simavr return
// exactly that code. simavr's own ADC arithmetic (mV * 1023 / vref, truncated) is therefore bypassed on purpose.
//
// Stub layout (adc_test_stub.S): byte 0 `call adc_init`, byte 4 stop; byte 6 `call adc_oversample64`, byte 10 stop.
#include <simavr/avr_adc.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
#include <simavr/sim_irq.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../simulations/analog_models.h"
#include "adc_oversample_ref.h"

namespace {

constexpr uint32_t INIT_PC = 0;
constexpr uint32_t INIT_DONE_PC = 4;
constexpr uint32_t RUN_PC = 6;
constexpr uint32_t RUN_DONE_PC = 10;
constexpr unsigned STEP_LIMIT = 2000000;
constexpr uint16_t OCR0A_ADDR = 0x47;  // data-space address of OCR0A on the ATmega328P
constexpr uint32_t CPU_HZ = 16000000;
constexpr uint32_t VREF_MV = 5000;
constexpr double LSB = analog::LSB;

// A normal ATmega328P conversion takes 13 ADC clocks (datasheet); the ADC clock is the CPU clock / 128.
constexpr uint64_t ADC_CONVERSION_CYCLES = 13ULL * 128ULL;
constexpr unsigned SAMPLES_PER_READING = 64;

struct Analog {
  avr_t *avr = nullptr;
  double sensorV = 0;
  std::vector<uint8_t> ocrLog;
  std::array<uint32_t, 1024> mvForCode{};
};

// Millivolts that make simavr's converter (mV * 1023 / vref, truncated) return exactly `code`.
bool buildMvTable(std::array<uint32_t, 1024> &mv) {
  for (uint32_t code = 0; code < 1024; code++) {
    mv[code] = (code * VREF_MV + 1022U) / 1023U;  // ceil(code * vref / 1023)
    if (mv[code] * 1023U / VREF_MV != code) return false;
  }
  return true;
}

void onConversionStart(avr_irq_t *, uint32_t, void *param) {
  auto *a = static_cast<Analog *>(param);
  const uint8_t ocr = a->avr->data[OCR0A_ADDR];
  a->ocrLog.push_back(ocr);
  const int code = analog::adcCode(a->sensorV + adc_ref::offsetLsb(ocr) * LSB);
  avr_raise_irq(avr_io_getirq(a->avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC0), a->mvForCode[static_cast<size_t>(code)]);
}

bool runTo(avr_t *avr, uint32_t startPc, uint32_t stopPc) {
  avr->pc = startPc;
  avr->state = cpu_Running;
  unsigned steps = 0;
  while (avr->pc != stopPc && steps++ < STEP_LIMIT) avr_run(avr);
  return avr->pc == stopPc;
}

struct Reading {
  uint16_t sum = 0;
  uint64_t cycles = 0;
  std::vector<uint8_t> ocr;
};

bool oversample(Analog &a, double sensorV, bool dither, Reading &out) {
  a.sensorV = sensorV;
  a.ocrLog.clear();
  a.avr->data[24] = dither ? 1 : 0;
  const avr_cycle_count_t start = a.avr->cycle;
  if (!runTo(a.avr, RUN_PC, RUN_DONE_PC)) return false;
  out.cycles = a.avr->cycle - start;
  out.sum = static_cast<uint16_t>(a.avr->data[24] + 256U * a.avr->data[25]);
  out.ocr = a.ocrLog;
  return true;
}

struct ErrorStats {
  double sum2 = 0;
  double maxAbs = 0;
  unsigned n = 0;
  void add(double e) {
    sum2 += e * e;
    maxAbs = std::max(maxAbs, std::fabs(e));
    n++;
  }
  double rms() const { return n ? std::sqrt(sum2 / n) : 0.0; }
};

struct Check {
  int failures = 0;
  void expect(bool ok, const char *what) {
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    if (!ok) failures++;
  }
};

}  // namespace

int main(int argc, char **argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s firmware.elf\n", argv[0]);
    return 2;
  }
  elf_firmware_t firmware;
  std::memset(&firmware, 0, sizeof firmware);
  if (elf_read_firmware(argv[1], &firmware) != 0) {
    std::fprintf(stderr, "cannot read %s\n", argv[1]);
    return 2;
  }
  avr_t *avr = avr_make_mcu_by_name("atmega328p");
  if (avr == nullptr) {
    std::fprintf(stderr, "simavr does not know atmega328p\n");
    return 2;
  }
  avr_init(avr);
  avr->frequency = CPU_HZ;
  avr->vcc = avr->avcc = avr->aref = VREF_MV;
  avr_load_firmware(avr, &firmware);
  avr_reset(avr);

  const bool layoutOk = avr->flash[0] == 0x0E && avr->flash[1] == 0x94 && avr->flash[4] == 0xFF &&
                        avr->flash[5] == 0xCF && avr->flash[6] == 0x0E && avr->flash[7] == 0x94 &&
                        avr->flash[10] == 0xFF && avr->flash[11] == 0xCF;
  if (!layoutOk) {
    std::fprintf(stderr, "adc_test_stub.S is not laid out as expected\n");
    return 2;
  }

  Analog analog;
  analog.avr = avr;
  if (!buildMvTable(analog.mvForCode)) {
    std::fprintf(stderr, "cannot map every ADC code to a millivolt value\n");
    return 2;
  }
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_OUT_TRIGGER), onConversionStart, &analog);

  if (!runTo(avr, INIT_PC, INIT_DONE_PC)) {
    std::fprintf(stderr, "adc_init did not finish\n");
    return 2;
  }

  // ---- Sweep: 8 LSB starting at 1.000 V in 0.02 LSB steps, the same sweep as sim_dither ----
  constexpr int POINTS = 401;
  adc_ref::Lfsr refLfsr;
  analog::Dither modelDither(12345);  // the project's model dither (mt19937 triangular), for comparison

  ErrorStats errNoDither;
  ErrorStats errDither;
  ErrorStats errModel;
  unsigned sumMismatches = 0;
  unsigned ocrMismatches = 0;
  unsigned runFailures = 0;
  unsigned sumOverflow = 0;
  uint64_t cyclesNoDither = 0;
  uint64_t cyclesDither = 0;
  std::vector<double> dither;  // offsets in LSB, in the order the assembly produced them

  for (int i = 0; i < POINTS; i++) {
    const double v = 1.0 + i * 0.02 * LSB;
    const double inputCounts = v / LSB;
    for (const bool useDither : {false, true}) {
      Reading asmRead;
      if (!oversample(analog, v, useDither, asmRead)) {
        runFailures++;
        continue;
      }
      const adc_ref::Result ref = adc_ref::oversample64(
          refLfsr, useDither, [&](uint8_t ocr) { return analog::adcCode(v + adc_ref::offsetLsb(ocr) * LSB); });
      if (asmRead.sum != ref.sum) sumMismatches++;
      if (!std::equal(ref.ocr.begin(), ref.ocr.end(), asmRead.ocr.begin(), asmRead.ocr.end())) ocrMismatches++;
      if (asmRead.sum > 64U * 1023U) sumOverflow++;
      const double err = asmRead.sum / 64.0 - inputCounts;
      (useDither ? errDither : errNoDither).add(err);
      (useDither ? cyclesDither : cyclesNoDither) += asmRead.cycles;
      if (useDither) {
        for (const uint8_t o : asmRead.ocr) dither.push_back(adc_ref::offsetLsb(o));
      }
    }
    // The project's floating point model of the same measurement, for comparison.
    double s = 0;
    for (unsigned k = 0; k < 64; k++) s += analog::adcCode(v + modelDither.tpdf() * LSB);
    errModel.add(s / 64.0 - inputCounts);
  }

  // ---- Dither signal statistics, from what the assembly actually produced ----
  double mean = 0;
  double meanSq = 0;
  double lag1 = 0;
  unsigned inner = 0;
  double peak = 0;
  for (size_t i = 0; i < dither.size(); i++) {
    mean += dither[i];
    meanSq += dither[i] * dither[i];
    if (std::fabs(dither[i]) < 0.5) inner++;
    peak = std::max(peak, std::fabs(dither[i]));
    if (i + 1 < dither.size()) lag1 += dither[i] * dither[i + 1];
  }
  const double n = static_cast<double>(dither.size());
  mean /= n;
  const double rmsDither = std::sqrt(meanSq / n);
  const double autocorr = lag1 / meanSq;
  const double innerFraction = inner / n;

  const double readingsEach = POINTS;
  const double cyclesNo = static_cast<double>(cyclesNoDither) / readingsEach;
  const double cyclesYes = static_cast<double>(cyclesDither) / readingsEach;
  const double perSampleNo = cyclesNo / SAMPLES_PER_READING;
  const double perSampleYes = cyclesYes / SAMPLES_PER_READING;
  const double ditherOverhead = perSampleYes - perSampleNo;

  std::printf("adc_oversample64 on simulated ATmega328P: %d inputs x (no dither, dither), 64 samples each\n", POINTS);
  std::printf("  flash image %u bytes\n\n", firmware.flashsize);
  std::printf("Error of the 64-sample average, in LSB (recovered - true input), same sweep as sim_dither:\n");
  std::printf("  %-34s  rms %.4f  max %.4f\n", "no dither (assembly)", errNoDither.rms(), errNoDither.maxAbs);
  std::printf("  %-34s  rms %.4f  max %.4f\n", "LFSR dither (assembly)", errDither.rms(), errDither.maxAbs);
  std::printf("  %-34s  rms %.4f  max %.4f\n", "TPDF dither (project C++ model)", errModel.rms(), errModel.maxAbs);
  std::printf("  %-34s  rms 0.2886  max 0.5000 / dither rms 0.0598  max 0.2062\n", "README (sim_dither)");
  std::printf("\nDither signal produced by the assembly (%zu samples, in LSB at the ADC input):\n", dither.size());
  std::printf("  mean %+.4f   rms %.4f (TPDF +-1 LSB: 0.408)   peak %.4f   P(|x|<0.5) %.3f (TPDF: 0.750)\n", mean,
              rmsDither, peak, innerFraction);
  std::printf("  lag-1 autocorrelation %+.4f\n", autocorr);
  std::printf("\nTiming of one 64-sample call, simulated (cycles at 16 MHz):\n");
  std::printf("  no dither : %.0f cycles = %.2f ms  (%.1f per sample; the ADC conversion alone is %llu)\n", cyclesNo,
              cyclesNo / CPU_HZ * 1e3, perSampleNo, static_cast<unsigned long long>(ADC_CONVERSION_CYCLES));
  std::printf("  dither    : %.0f cycles = %.2f ms  (%.1f per sample)\n", cyclesYes, cyclesYes / CPU_HZ * 1e3,
              perSampleYes);
  std::printf("  LFSR dither costs %.0f cycles = %.1f us per sample (%.1f %% more time)\n\n", ditherOverhead,
              ditherOverhead / CPU_HZ * 1e6, 100.0 * ditherOverhead / perSampleNo);

  Check c;
  c.expect(runFailures == 0, "every call returned");
  c.expect(sumMismatches == 0, "assembly sum equals the C++ reference for every reading");
  c.expect(ocrMismatches == 0, "assembly OCR0A (dither) sequence equals the C++ reference for every reading");
  c.expect(sumOverflow == 0, "sums never exceed 64 x 1023 = 65472");
  c.expect(std::fabs(errNoDither.rms() - 0.2887) < 0.01 && errNoDither.maxAbs <= 0.5 + 1e-9,
           "no dither: rms about 0.289 LSB and max at most 0.5 LSB (the staircase)");
  c.expect(errDither.rms() < 0.075 && errDither.rms() < 0.35 * errNoDither.rms(),
           "dither: rms below 0.075 LSB and under 35% of the undithered error");
  c.expect(errDither.maxAbs < 0.30, "dither: max error below 0.30 LSB");
  c.expect(std::fabs(errDither.rms() - errModel.rms()) < 0.015,
           "dither rms within 0.015 LSB of the project's C++ model");
  c.expect(std::fabs(mean) < 0.005, "dither mean is zero (within 0.005 LSB)");
  c.expect(std::fabs(rmsDither - 0.408) < 0.01, "dither rms is 0.408 LSB (within 0.01)");
  c.expect(std::fabs(innerFraction - 0.75) < 0.02, "dither is triangular: P(|x| < 0.5 LSB) = 0.75 (within 0.02)");
  c.expect(peak <= 127.0 / 128.0 + 1e-9, "dither peak stays within +-1 LSB");
  c.expect(std::fabs(autocorr) < 0.02, "successive dither values are uncorrelated (lag-1 below 0.02)");
  c.expect(
      perSampleNo >= ADC_CONVERSION_CYCLES && perSampleNo < ADC_CONVERSION_CYCLES + 100,
      "simavr ADC timing matches the datasheet: 13 clocks x 128 = 1664 cycles per conversion, plus a little loop code");
  c.expect(ditherOverhead > 50 && ditherOverhead < 250,
           "LFSR dither generation costs between 50 and 250 cycles per sample");
  std::printf("\n%s\n", c.failures == 0 ? "all checks passed" : "CHECKS FAILED");
  avr_terminate(avr);
  return c.failures == 0 ? 0 : 1;
}
