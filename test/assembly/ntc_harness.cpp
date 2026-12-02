// simavr harness for ntc_lookup.S: runs the AVR routine on a simulated ATmega328P for every ADC code and compares
// the result with the C++ reference (ntc_fixed.h), which must match exactly.
//
//   Build: g++ -std=c++17 -Wall -Wextra -I. -o ntc_harness ntc_harness.cpp -lsimavr
//   Run:   ./ntc_harness path/to/ntc.elf
//
// How a call works: the test stub (ntc_test_stub.S) is at flash address 0 and does `call ntc_lookup`, then spins
// at byte address 4. For each code the harness loads r25:r24, sets the program counter to 0 and steps the core
// until the program counter reaches 4. The cycle count therefore includes the CALL and the RET.
//
// Also checked, per call: the avr-gcc ABI (r2..r17, r28, r29 and the stack pointer preserved, r1 zero on return).
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "ntc_fixed.h"

namespace {

constexpr uint32_t DONE_PC = 4;        // byte address of ntc_test_done (see ntc_test_stub.S)
constexpr unsigned STEP_LIMIT = 1000;  // instructions; a call takes about 30
constexpr uint16_t SPL_ADDR = 0x5D;    // data-space address of SPL; SPH follows at 0x5E
constexpr uint32_t CPU_HZ = 16000000;

struct Stats {
  uint64_t min = UINT64_MAX;
  uint64_t max = 0;
  uint64_t total = 0;
  unsigned n = 0;
  void add(uint64_t c) {
    min = std::min(min, c);
    max = std::max(max, c);
    total += c;
    n++;
  }
  double mean() const { return n ? static_cast<double>(total) / n : 0.0; }
};

// 16-bit value from two consecutive data-space bytes (little endian), using unsigned arithmetic.
uint16_t readWord(const avr_t *avr, unsigned lowAddr) {
  return static_cast<uint16_t>(avr->data[lowAddr] + 256U * avr->data[lowAddr + 1]);
}

// Registers the ABI says a called function must preserve (besides r28/r29, the frame pointer).
const int CALLEE_SAVED[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 28, 29};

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
  avr_load_firmware(avr, &firmware);
  avr_reset(avr);

  // The stub must be where the harness expects it: CALL (0x940E) at address 0, RJMP .-2 (0xCFFF) at address 4.
  if (avr->flash[0] != 0x0E || avr->flash[1] != 0x94 || avr->flash[4] != 0xFF || avr->flash[5] != 0xCF) {
    std::fprintf(stderr, "ntc_test_stub.S is not at flash address 0 as expected\n");
    return 2;
  }

  int mismatches = 0;
  int abiViolations = 0;
  int stuck = 0;
  Stats inRange;
  Stats outOfRange;
  const uint16_t spBefore = readWord(avr, SPL_ADDR);

  for (uint16_t code = 0; code < 1024; code++) {
    for (const int r : CALLEE_SAVED) avr->data[r] = static_cast<uint8_t>(0xA0 + r);
    avr->data[1] = 0;  // the zero register, as avr-gcc guarantees on entry
    avr->data[24] = static_cast<uint8_t>(code % 256U);
    avr->data[25] = static_cast<uint8_t>(code / 256U);
    avr->pc = 0;
    avr->state = cpu_Running;

    const avr_cycle_count_t start = avr->cycle;
    unsigned steps = 0;
    while (avr->pc != DONE_PC && steps++ < STEP_LIMIT) avr_run(avr);
    if (avr->pc != DONE_PC) {
      std::printf("code %4u: did not return within %u instructions\n", code, STEP_LIMIT);
      stuck++;
      continue;
    }
    const uint64_t cycles = avr->cycle - start;

    const auto got = static_cast<int16_t>(readWord(avr, 24));
    const int16_t want = ntc_fixed::temperature(code);
    if (got != want) {
      if (mismatches < 10) std::printf("code %4u: assembly %d, reference %d\n", code, got, want);
      mismatches++;
    }
    (want == ntc_fixed::OUT_OF_RANGE ? outOfRange : inRange).add(cycles);

    bool abiOk = avr->data[1] == 0;
    for (const int r : CALLEE_SAVED) abiOk = abiOk && avr->data[r] == static_cast<uint8_t>(0xA0 + r);
    const uint16_t spAfter = readWord(avr, SPL_ADDR);
    abiOk = abiOk && spAfter == spBefore;
    if (!abiOk) {
      if (abiViolations < 10) std::printf("code %4u: ABI violation (callee-saved register, r1 or SP changed)\n", code);
      abiViolations++;
    }
  }

  std::printf("ntc_lookup on simulated ATmega328P at %u MHz, flash image %u bytes\n", CPU_HZ / 1000000,
              firmware.flashsize);
  std::printf("  codes tested            : 1024 (%u in range, %u out of range)\n", inRange.n, outOfRange.n);
  std::printf("  mismatches vs reference : %d\n", mismatches);
  std::printf("  ABI violations          : %d\n", abiViolations);
  std::printf("  calls that did not end  : %d\n", stuck);
  std::printf("  cycles, in range        : min %llu, mean %.1f, max %llu  (%.2f us at 16 MHz, CALL and RET included)\n",
              static_cast<unsigned long long>(inRange.min), inRange.mean(),
              static_cast<unsigned long long>(inRange.max), static_cast<double>(inRange.max) / CPU_HZ * 1e6);
  std::printf("  cycles, out of range    : min %llu, max %llu\n", static_cast<unsigned long long>(outOfRange.min),
              static_cast<unsigned long long>(outOfRange.max));
  avr_terminate(avr);
  return (mismatches == 0 && abiViolations == 0 && stuck == 0) ? 0 : 1;
}
