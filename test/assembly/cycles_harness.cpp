// simavr harness for clock cycles: checks how many CPU clock cycles simavr charges for each kind of instruction
// (instr_timing.S) against the ATmega328P datasheet's instruction set summary, and measures the period of the
// blink example (blink.S) against the cycle count worked out in that file.
//
//   Build: g++ -std=c++17 -Wall -Wextra -I. -o cycles_harness cycles_harness.cpp -lsimavr
//   Run:   ./cycles_harness instr_timing.elf blink.elf
//
// instr_timing.S has one 8-byte block per instruction. For each block the harness sets the program counter to the
// block, prepares registers and flags, runs exactly one instruction with avr_run(), and reads the cycle counter.
#include <simavr/avr_ioport.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
#include <simavr/sim_irq.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

namespace {

constexpr uint32_t CPU_HZ = 16000000;
constexpr unsigned BLOCK_BYTES = 8;
constexpr unsigned SREG_Z = 1;       // index of the Z flag in avr->sreg[]
constexpr uint16_t SPL_ADDR = 0x5D;  // data-space addresses of the stack pointer
constexpr uint16_t SPH_ADDR = 0x5E;

// Values that blink.S is built with; the period formula below must match the comment in blink.S.
constexpr uint64_t BLINK_N_INNER = 62500;
constexpr uint64_t BLINK_PASSES = 32;
constexpr uint64_t BLINK_PERIOD_CYCLES = BLINK_PASSES * 4 * BLINK_N_INNER + 132;  // 128 N + 132 for 32 passes

struct Case {
  const char *name;
  uint16_t opcode;  // first opcode word of the block, a guard against a table that is out of order
  unsigned cycles;  // datasheet, ATmega328P
  std::function<void(avr_t *)> setup;
};

void noSetup(avr_t *) {}
void zFlag(avr_t *a, bool z) { a->sreg[SREG_Z] = z ? 1 : 0; }
void bit0(avr_t *a, bool set) { a->data[16] = set ? 1 : 0; }
void lowStack(avr_t *a) {  // keep RET/RETI's two popped bytes inside RAM
  a->data[SPL_ADDR] = 0xF0;
  a->data[SPH_ADDR] = 0x08;
}

// Order and opcodes must match instr_timing.S. Cycle counts are from the ATmega328P datasheet (16-bit PC).
std::vector<Case> cases() {
  return {
      {"NOP", 0x0000, 1, noSetup},
      {"LDI", 0xE001, 1, noSetup},
      {"MOV", 0x2F01, 1, noSetup},
      {"MOVW", 0x01CD, 1, noSetup},
      {"ADD", 0x0F01, 1, noSetup},
      {"EOR", 0x2701, 1, noSetup},
      {"INC", 0x9503, 1, noSetup},
      {"LSR", 0x9506, 1, noSetup},
      {"SWAP", 0x9502, 1, noSetup},
      {"CPI", 0x3005, 1, noSetup},
      {"ADIW", 0x9601, 2, noSetup},
      {"SBIW", 0x9701, 2, noSetup},
      {"MUL", 0x9F01, 2, noSetup},
      {"LDS", 0x9100, 2, noSetup},
      {"STS", 0x9300, 2, noSetup},
      {"LD Rd, X", 0x910C, 2,
       [](avr_t *a) {
         a->data[26] = 0x00;
         a->data[27] = 0x01;
       }},
      {"ST X, Rr", 0x930C, 2,
       [](avr_t *a) {
         a->data[26] = 0x00;
         a->data[27] = 0x01;
       }},
      {"PUSH", 0x930F, 2, noSetup},
      {"POP", 0x910F, 2, lowStack},
      {"IN", 0xB70F, 1, noSetup},
      {"OUT", 0xB905, 1, noSetup},
      {"SBI", 0x9A28, 2, noSetup},
      {"CBI", 0x9828, 2, noSetup},
      {"LPM Rd, Z", 0x9104, 3, noSetup},
      {"RJMP", 0xC000, 2, noSetup},
      {"JMP", 0x940C, 3, noSetup},
      {"RCALL", 0xD000, 3, noSetup},
      {"CALL", 0x940E, 4, noSetup},
      {"RET", 0x9508, 4, lowStack},
      {"RETI", 0x9518, 4, lowStack},
      {"BRNE, taken", 0xF401, 2, [](avr_t *a) { zFlag(a, false); }},
      {"BRNE, not taken", 0xF401, 1, [](avr_t *a) { zFlag(a, true); }},
      {"SBRC, skips 1 word", 0xFD00, 2, [](avr_t *a) { bit0(a, false); }},
      {"SBRC, no skip", 0xFD00, 1, [](avr_t *a) { bit0(a, true); }},
      {"SBRC, skips 2 words", 0xFD00, 3, [](avr_t *a) { bit0(a, false); }},
      {"CLI", 0x94F8, 1, noSetup},
      {"SEI", 0x9478, 1, noSetup},
  };
}

bool loadChip(const char *elf, avr_t *&avr) {
  elf_firmware_t firmware;
  std::memset(&firmware, 0, sizeof firmware);
  if (elf_read_firmware(elf, &firmware) != 0) return false;
  avr = avr_make_mcu_by_name("atmega328p");
  if (avr == nullptr) return false;
  avr_init(avr);
  avr->frequency = CPU_HZ;
  avr->sleep = [](avr_t *, avr_cycle_count_t) {};
  avr_load_firmware(avr, &firmware);
  avr_reset(avr);
  return true;
}

struct Toggles {
  avr_t *avr = nullptr;
  std::vector<uint64_t> cycles;
};

void onToggle(avr_irq_t *, uint32_t, void *param) {
  auto *t = static_cast<Toggles *>(param);
  t->cycles.push_back(t->avr->cycle);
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
  if (argc != 3) {
    std::fprintf(stderr, "usage: %s instr_timing.elf blink.elf\n", argv[0]);
    return 2;
  }
  Check c;

  // ---- Instruction timing ----
  avr_t *avr = nullptr;
  if (!loadChip(argv[1], avr)) {
    std::fprintf(stderr, "cannot load %s\n", argv[1]);
    return 2;
  }
  const std::vector<Case> table = cases();
  std::printf("Clock cycles per instruction on simulated ATmega328P (datasheet value / simavr):\n");
  int cycleMismatches = 0;
  int opcodeMismatches = 0;
  for (size_t i = 0; i < table.size(); i++) {
    const auto address = static_cast<unsigned>(i) * BLOCK_BYTES;  // case i is block i of instr_timing.S
    const uint16_t opcode = static_cast<uint16_t>(avr->flash[address] + 256U * avr->flash[address + 1]);
    avr_reset(avr);
    table[i].setup(avr);
    avr->pc = address;
    avr->state = cpu_Running;
    const avr_cycle_count_t before = avr->cycle;
    avr_run(avr);
    const unsigned measured = static_cast<unsigned>(avr->cycle - before);
    const bool opOk = opcode == table[i].opcode;
    const bool cyOk = measured == table[i].cycles;
    if (!opOk) opcodeMismatches++;
    if (!cyOk) cycleMismatches++;
    std::printf("  %-20s datasheet %u  simavr %u  %s%s\n", table[i].name, table[i].cycles, measured,
                cyOk ? "" : "MISMATCH", opOk ? "" : " (wrong opcode in block)");
  }
  avr_terminate(avr);
  c.expect(opcodeMismatches == 0, "every block of instr_timing.S holds the instruction the table expects");
  c.expect(cycleMismatches == 0, "simavr charges the datasheet number of cycles for every instruction tested");

  // ---- Blink period ----
  avr_t *blink = nullptr;
  if (!loadChip(argv[2], blink)) {
    std::fprintf(stderr, "cannot load %s\n", argv[2]);
    return 2;
  }
  Toggles toggles;
  toggles.avr = blink;
  avr_irq_register_notify(avr_io_getirq(blink, AVR_IOCTL_IOPORT_GETIRQ('B'), IOPORT_IRQ_PIN5), onToggle, &toggles);
  while (toggles.cycles.size() < 5 && blink->cycle < 100ULL * CPU_HZ) avr_run(blink);
  avr_terminate(blink);
  bool allEqual = toggles.cycles.size() >= 4;
  uint64_t first = 0;
  for (size_t i = 2; i < toggles.cycles.size(); i++) {  // skip the start-up event(s) of the pin
    const uint64_t d = toggles.cycles[i] - toggles.cycles[i - 1];
    if (i == 2) first = d;
    allEqual = allEqual && d == first;
  }
  std::printf(
      "\nblink.S: PB5 toggles %zu times; time between toggles %llu cycles = %.5f ms (formula 128 x %llu + 132 = "
      "%llu)\n",
      toggles.cycles.size(), static_cast<unsigned long long>(first), static_cast<double>(first) / CPU_HZ * 1e3,
      static_cast<unsigned long long>(BLINK_N_INNER), static_cast<unsigned long long>(BLINK_PERIOD_CYCLES));
  c.expect(allEqual && first == BLINK_PERIOD_CYCLES, "blink period equals the cycle count worked out in blink.S");

  std::printf("\n%s\n", c.failures == 0 ? "all checks passed" : "CHECKS FAILED");
  return c.failures == 0 ? 0 : 1;
}
