// simavr harness for timer_tick.S: runs the Timer1 1 Hz tick and the millis() polling loop on a simulated
// ATmega328P and checks them against the timer arithmetic of sim_timer.cpp and the sampling model of
// sim_sampling.cpp (sampling_model.h).
//
//   Build: g++ -std=c++17 -Wall -Wextra -I. -o tick_harness tick_harness.cpp -lsimavr
//   Run:   ./tick_harness path/to/tick.elf
//
// The program reads its mode from pins PD1:PD0 at start, which the harness drives: 0 polling, 1 interrupt flag,
// 2 idle sleep. A fresh simulated chip is used for each mode. The program toggles PB5 for every reading and PB4
// at the start of every Timer1 interrupt; the harness timestamps each toggle with simavr's cycle counter.
#include <simavr/avr_ioport.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
#include <simavr/sim_irq.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../simulations/sampling_model.h"
#include "../simulations/timer_model.h"

namespace {

constexpr uint32_t CPU_HZ = 16000000;
constexpr double CYCLES_PER_MS = CPU_HZ / 1000.0;
constexpr uint64_t TICK_CYCLES = 16000000;         // 1024 * (15624 + 1)
constexpr uint32_t TRAP_PC = 0x68;                 // bad_irq: reached only by an unexpected interrupt or a bad mode
constexpr uint64_t IGNORE_BEFORE_CYCLE = 1000000;  // pin setup at start-up also moves the pins; skip it
constexpr int INTERVALS = 60;                      // readings = INTERVALS + 1
constexpr int SLEEP_TICKS = 20;

// The pass time of timer_tick.S: 2000 + byte * 148 loop iterations of 4 cycles, byte uniform 0..255.
constexpr double PASS_MIN_MS = 2000.0 * 4.0 / CYCLES_PER_MS;
constexpr double PASS_MAX_MS = (2000.0 + 255.0 * 148.0) * 4.0 / CYCLES_PER_MS;

struct Events {
  avr_t *avr = nullptr;
  std::vector<uint64_t> readings;  // PB5 toggles
  std::vector<uint64_t> ticks;     // PB4 toggles
};

void onReading(avr_irq_t *, uint32_t, void *param) {
  auto *e = static_cast<Events *>(param);
  if (e->avr->cycle > IGNORE_BEFORE_CYCLE) e->readings.push_back(e->avr->cycle);
}

void onTick(avr_irq_t *, uint32_t, void *param) {
  auto *e = static_cast<Events *>(param);
  if (e->avr->cycle > IGNORE_BEFORE_CYCLE) e->ticks.push_back(e->avr->cycle);
}

// By default simavr sleeps in real time while the CPU sleeps; make it return at once.
void noSleep(avr_t *, avr_cycle_count_t) {}

struct Run {
  Events events;
  bool trapped = false;
  bool finished = false;
  uint64_t endCycle = 0;
};

// Run the program in `mode` until it has produced `wantReadings` readings or `wantTicks` ticks.
bool runMode(const char *elf, unsigned mode, size_t wantReadings, size_t wantTicks, Run &run) {
  elf_firmware_t firmware;
  std::memset(&firmware, 0, sizeof firmware);
  if (elf_read_firmware(elf, &firmware) != 0) return false;
  avr_t *avr = avr_make_mcu_by_name("atmega328p");
  if (avr == nullptr) return false;
  avr_init(avr);
  avr->frequency = CPU_HZ;
  avr->sleep = noSleep;
  avr_load_firmware(avr, &firmware);
  avr_reset(avr);

  run.events.avr = avr;
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), IOPORT_IRQ_PIN5), onReading, &run.events);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), IOPORT_IRQ_PIN4), onTick, &run.events);
  // The mode "jumper": PD0 and PD1.
  avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), IOPORT_IRQ_PIN0), mode % 2U);
  avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), IOPORT_IRQ_PIN1), mode / 2U);

  const uint64_t seconds = (wantReadings > wantTicks ? wantReadings : wantTicks) + 5;
  const uint64_t cycleLimit = seconds * TICK_CYCLES * 11 / 10;
  while (avr->cycle < cycleLimit) {
    avr_run(avr);
    if (avr->pc == TRAP_PC) {
      run.trapped = true;
      break;
    }
    if (run.events.readings.size() >= wantReadings && run.events.ticks.size() >= wantTicks) {
      run.finished = true;
      break;
    }
  }
  run.endCycle = avr->cycle;
  avr_terminate(avr);
  return true;
}

struct Summary {
  double mean = 0, sd = 0, mn = 0, mx = 0;
};

// Mean, sample standard deviation, min and max. An empty or one-element vector gives zeros (the checks then fail).
Summary summarize(const std::vector<double> &v) {
  Summary s;
  if (v.size() < 2) return s;
  s.mn = s.mx = v[0];
  for (const double x : v) {
    s.mean += x;
    s.mn = std::min(s.mn, x);
    s.mx = std::max(s.mx, x);
  }
  s.mean /= static_cast<double>(v.size());
  double q = 0;
  for (const double x : v) q += (x - s.mean) * (x - s.mean);
  s.sd = std::sqrt(q / static_cast<double>(v.size() - 1));
  return s;
}

std::vector<double> intervalsMs(const std::vector<uint64_t> &t) {
  std::vector<double> d;
  for (size_t i = 1; i < t.size(); i++) d.push_back(static_cast<double>(t[i] - t[i - 1]) / CYCLES_PER_MS);
  return d;
}

// Largest |t[k] - t[0] - k * period|, in the same unit as `period`.
double maxDrift(const std::vector<uint64_t> &t, double periodCycles) {
  double worst = 0;
  if (t.empty()) return worst;
  for (size_t k = 0; k < t.size(); k++) {
    worst = std::max(worst, std::fabs(static_cast<double>(t[k] - t[0]) - static_cast<double>(k) * periodCycles));
  }
  return worst;
}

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
  Check c;

  // The program text must have the vector table the harness assumes: JMP (0x940C) in the first vector and
  // the trap loop at byte address 0x68.
  {
    elf_firmware_t fw;
    std::memset(&fw, 0, sizeof fw);
    if (elf_read_firmware(argv[1], &fw) != 0) {
      std::fprintf(stderr, "cannot read %s\n", argv[1]);
      return 2;
    }
    if (fw.flash[0] != 0x0C || fw.flash[1] != 0x94 || fw.flash[TRAP_PC] != 0xFF || fw.flash[TRAP_PC + 1] != 0xCF) {
      std::fprintf(stderr, "timer_tick.S does not have the expected vector table\n");
      return 2;
    }
  }

  // ---- The timer arithmetic of sim_timer.cpp ----
  const timer::Best best = timer::search(1.0, {1, 8, 64, 256, 1024}, 65536);
  std::printf("sim_timer.cpp: 1 s on Timer1 = prescaler %d, OCR1A %ld, error %.3f ppm\n\n", best.presc, best.count - 1,
              best.err_ppm);

  // ---- Mode 2: idle sleep, interrupt only ----
  Run sleepRun;
  if (!runMode(argv[1], 2, 0, SLEEP_TICKS, sleepRun)) return 2;
  std::printf("Mode 2 (Timer1 interrupt, CPU asleep): %zu ticks\n", sleepRun.events.ticks.size());
  uint64_t minI = sleepRun.events.ticks.size() < 2 ? 0 : UINT64_MAX;
  uint64_t maxI = 0;
  for (size_t i = 1; i < sleepRun.events.ticks.size(); i++) {
    const uint64_t d = sleepRun.events.ticks[i] - sleepRun.events.ticks[i - 1];
    minI = std::min(minI, d);
    maxI = std::max(maxI, d);
  }
  std::printf("  interval between interrupts: min %llu, max %llu cycles\n\n", static_cast<unsigned long long>(minI),
              static_cast<unsigned long long>(maxI));
  c.expect(sleepRun.finished && !sleepRun.trapped, "mode 2 ran to completion without an unexpected interrupt");
  c.expect(best.presc == 1024 && best.count - 1 == 15624, "sim_timer.cpp picks prescaler 1024 and OCR1A 15624 for 1 s");
  c.expect(minI == TICK_CYCLES && maxI == TICK_CYCLES,
           "every interval is exactly 16,000,000 cycles (1024 x 15625) when the CPU is idle");

  // ---- Mode 1: interrupt flag, busy main loop ----
  Run intRun;
  if (!runMode(argv[1], 1, INTERVALS + 1, INTERVALS + 2, intRun)) return 2;  // one more tick bounds the last reading
  const Events &ie = intRun.events;
  uint64_t tMin = UINT64_MAX;
  uint64_t tMax = 0;
  for (size_t i = 1; i < ie.ticks.size(); i++) {
    const uint64_t d = ie.ticks[i] - ie.ticks[i - 1];
    tMin = std::min(tMin, d);
    tMax = std::max(tMax, d);
  }
  const double tickDrift = maxDrift(ie.ticks, static_cast<double>(TICK_CYCLES));
  std::vector<double> intRead = intervalsMs(ie.readings);
  Summary is = summarize(intRead);
  std::vector<double> latency;
  bool paired = ie.readings.size() >= INTERVALS + 1 && ie.ticks.size() >= INTERVALS + 2;
  for (size_t k = 0; paired && k < ie.readings.size(); k++) {
    if (ie.readings[k] < ie.ticks[k] || ie.readings[k] >= ie.ticks[k + 1]) paired = false;
    latency.push_back(static_cast<double>(ie.readings[k] - ie.ticks[k]) / CYCLES_PER_MS);
  }
  Summary ls = latency.empty() ? Summary{} : summarize(latency);
  const double intDriftMs = maxDrift(ie.readings, 1000.0 * CYCLES_PER_MS) / CYCLES_PER_MS;

  // ---- Mode 0: millis() polling, busy main loop ----
  Run pollRun;
  if (!runMode(argv[1], 0, INTERVALS + 1, 0, pollRun)) return 2;
  const Events &pe = pollRun.events;
  std::vector<double> pollRead = intervalsMs(pe.readings);
  Summary ps = summarize(pollRead);
  const double pollFinalDriftMs =
      pe.readings.size() < 2
          ? 0.0
          : (static_cast<double>(pe.readings.back() - pe.readings.front()) / CYCLES_PER_MS) - INTERVALS * 1000.0;

  // ---- The model of sim_sampling.cpp, with the same pass-time range, for comparison ----
  sampling::Params params;
  params.pass_min_ms = PASS_MIN_MS;
  params.pass_max_ms = PASS_MAX_MS;
  params.n_samples = INTERVALS + 1;
  const std::vector<double> modelPoll = sampling::runPolling(params);
  const std::vector<double> modelInt = sampling::runInterrupt(params);
  std::vector<double> mp;
  std::vector<double> mi;
  for (size_t i = 1; i < modelPoll.size(); i++) mp.push_back(modelPoll[i] - modelPoll[i - 1]);
  for (size_t i = 1; i < modelInt.size(); i++) mi.push_back(modelInt[i] - modelInt[i - 1]);
  const Summary mps = summarize(mp);
  const Summary mis = summarize(mi);
  const double lo = PASS_MIN_MS;
  const double hi = PASS_MAX_MS;
  const double resid = (lo * lo + lo * hi + hi * hi) / 3 / (lo + hi);  // E[d^2] / (2 E[d]), see sim_sampling.cpp
  const double expectedPollMean = 1000.0 + resid - 0.5;
  const double expectedDrift = INTERVALS * (resid - 0.5);

  std::printf("Mode 1 (Timer1 interrupt sets a flag, busy loop), %d intervals:\n", INTERVALS);
  std::printf(
      "  interrupt interval: min %llu, max %llu cycles (jitter %llu); worst drift from an ideal 1 s clock %.0f "
      "cycles\n",
      static_cast<unsigned long long>(tMin), static_cast<unsigned long long>(tMax),
      static_cast<unsigned long long>(tMax - tMin), tickDrift);
  std::printf("  reading interval ms: mean %.3f  sd %.3f  min %.3f  max %.3f   worst drift %.2f ms\n", is.mean, is.sd,
              is.mn, is.mx, intDriftMs);
  std::printf("  latency from interrupt to reading ms: mean %.3f  min %.3f  max %.3f\n", ls.mean, ls.mn, ls.mx);
  std::printf("  model (sim_sampling, same pass times): interval mean %.3f  sd %.3f\n\n", mis.mean, mis.sd);
  std::printf("Mode 0 (millis() polling, busy loop), %d intervals:\n", INTERVALS);
  std::printf(
      "  reading interval ms: mean %.3f  sd %.3f  min %.3f  max %.3f   drift after %d intervals %+.1f ms (expected "
      "%+.1f)\n",
      ps.mean, ps.sd, ps.mn, ps.mx, INTERVALS, pollFinalDriftMs, expectedDrift);
  std::printf("  model (sim_sampling, same pass times): interval mean %.3f  sd %.3f; expected mean %.3f\n\n", mps.mean,
              mps.sd, expectedPollMean);

  c.expect(intRun.finished && !intRun.trapped, "mode 1 ran to completion without an unexpected interrupt");
  c.expect(pollRun.finished && !pollRun.trapped, "mode 0 ran to completion without an unexpected interrupt");
  c.expect(tMax - tMin <= 16,
           "mode 1: interrupt-to-interrupt jitter is at most 16 cycles (one instruction + response)");
  c.expect(tickDrift <= 16, "mode 1: no accumulated drift: every interrupt is within 16 cycles of an ideal 1 s clock");
  c.expect(paired, "mode 1: reading k happens after interrupt k and before interrupt k + 1");
  c.expect(!latency.empty() && ls.mn >= 0.0 && ls.mx <= PASS_MAX_MS + 0.5,
           "mode 1: a reading follows its interrupt by less than one pass");
  c.expect(std::fabs(ls.mean - resid) < 1.2,
           "mode 1: mean latency matches E[d^2] / (2 E[d]) of the pass time (within 1.2 ms)");
  c.expect(intDriftMs <= PASS_MAX_MS + 0.5, "mode 1: reading drift stays within one pass time (no accumulation)");
  c.expect(std::fabs(is.mean - 1000.0) < 1.0, "mode 1: mean reading interval is 1000 ms (within 1 ms)");
  c.expect(std::fabs(ps.mean - expectedPollMean) < 1.0,
           "mode 0: mean polling interval matches 1000 + E[d^2] / (2 E[d]) - 0.5 ms (within 1 ms)");
  const double driftBand = 4.0 * 2.5 * std::sqrt(static_cast<double>(INTERVALS));  // 4 sigma of a sum of intervals
  c.expect(std::fabs(pollFinalDriftMs - expectedDrift) < driftBand,
           "mode 0: polling falls behind by N x (E[d^2] / (2 E[d]) - 0.5) ms over N intervals, within 4 sigma");
  c.expect(ps.mn >= 997.0, "mode 0: no polling interval shorter than 997 ms");
  c.expect(std::fabs(ps.mean - mps.mean) < 1.2, "mode 0: mean interval within 1.2 ms of the C++ sampling model");
  c.expect(std::fabs(ps.sd - mps.sd) < 0.9, "mode 0: interval spread within 0.9 ms of the C++ sampling model");
  c.expect(pollFinalDriftMs > 10.0 * intDriftMs, "polling drifts far more than the interrupt method");
  std::printf("\n%s\n", c.failures == 0 ? "all checks passed" : "CHECKS FAILED");
  return c.failures == 0 ? 0 : 1;
}
