# Implementation Plan: AVR assembly learning environment (simavr)

> **Retrospective document.** Written on 2026-12-03. Checked tasks record work that already exists, with evidence (commit hashes are in `git log`). Unchecked tasks are open and not committed to.

## Completed

- [x] 1. Toolchain, Makefile targets and `make doctor` checks for `avr-gcc`, simavr and its headers
  - Evidence: `Makefile`, `.github/workflows/ci.yml`; commits `8fbab2a`, `aa864bc`.
  - _Requirements: 1.1, 1.2, 1.3_

- [x] 2. NTC lookup routine with generated table, reference and harness
  - Evidence: `test/assembly/ntc_lookup.S`, `ntc_test_stub.S`, `ntc_fixed.h`, `ntc_harness.cpp`, `gen_ntc_table.cpp`; commit `8fbab2a`. Result: 0 mismatches over 1024 codes, 0 ABI violations, 66 cycles.
  - _Requirements: 2.1, 2.4_

- [x] 3. 64-sample dithered ADC reading with reference and harness (analog side modelled in the harness)
  - Evidence: `test/assembly/adc_oversample.S`, `adc_test_stub.S`, `adc_oversample_ref.h`, `adc_harness.cpp`; commit `52253cc`.
  - _Requirements: 2.2, 4.1_

- [x] 4. Timer1 tick and `millis()` polling program with its own vector table and harness
  - Evidence: `test/assembly/timer_tick.S`, `tick_harness.cpp`; commit `fa3b636`. Includes the `out PINx` workaround for the simavr `sbi` quirk and the no-op sleep callback.
  - _Requirements: 2.3, 2.5, 4.2, 4.3_

- [x] 5. Stop-on-address scheme for test stubs
  - Evidence: `test/assembly/ntc_test_stub.S`, `adc_test_stub.S`, layout checks in the harnesses.
  - _Requirements: 4.4_

- [x] 6. Per-instruction cycle check and the counted-loop blink example
  - Evidence: `test/assembly/instr_timing.S`, `blink.S`, `cycles_harness.cpp`; commit `4da2b5a`.
  - _Requirements: 3.1, 3.2, 4.5_

- [x] 7. Document the chip: pins, memory map, registers with widths, clock and cycles, workflow commands, diagrams
  - Evidence: `README.md` ("The microcontroller: ATmega328P", "Wiring diagram"), `test/assembly/README.md`, `test/unit/test_docs.py` (register tables and the documented `blink.S` commands are tested); commit `4da2b5a`.
  - _Requirements: 1.4, 5.1, 5.2, 5.3_

## Outstanding

- [ ] 8. Measure interrupt response and wake-from-sleep time on the simulator
  - Why open: only the datasheet value (4 cycles) is quoted.
  - _Requirements: 3.3_

- [ ] 9. Upload `blink.S` to a real Uno with `avrdude` and compare the blink period
  - Why open: no board and no `avrdude` here. The commands are documented and untested.
  - Done when: the measured LED period (for example with a logic analyser) is compared with 500.008 ms, and the README's "not run" note is replaced by the result.
  - _Requirements: 6.1, 6.2_

- [ ] 10. Add further routines with references and harnesses (candidates: 1-Wire bit-banging, Dallas CRC-8, fixed-point temperature to text, sleep and watchdog wake-up)
  - Why open: ideas only, not started, not committed to.
  - _Requirements: 7.1_

- [ ] 11. Automate the "break it on purpose" checks of the harnesses
  - Why open: the 27 deliberate breaks were applied by hand and are not recorded in a script.
  - Done when: a script applies each documented break to a copy of the program, runs its harness and requires a failure, and is part of a make target.
  - _Requirements: 7.2_
