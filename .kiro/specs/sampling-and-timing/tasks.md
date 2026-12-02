# Implementation Plan: Sampling and timing

> **Retrospective document.** Written on 2026-12-03. Checked tasks record work that already exists, with evidence. Unchecked tasks are open and are not committed to.

## Completed

- [x] 1. One reading per second by polling `millis()` in the firmware
  - Evidence: `src/main.cpp`, `test/unit/test_firmware.cpp`; commit `6018a5b`.
  - _Requirements: 1.1, 1.2_

- [x] 2. Timer compare-value search and its published results
  - Evidence: `test/simulations/timer_model.h`, `test/simulations/sim_timer.cpp`, `test/unit/test_timer_model.cpp`, `test/plots/timer.csv`, `test/plots/timer_sweep.csv`; commit `6018a5b`, refactored in `36d517c`.
  - _Requirements: 2.1, 2.2, 2.3, 2.4_

- [x] 3. Polling versus interrupt sampling model and its published results
  - Evidence: `test/simulations/sampling_model.h`, `test/simulations/sim_sampling.cpp`, `test/unit/test_sampling_model.cpp`, `test/plots/sampling.csv`.
  - _Requirements: 3.1, 3.2, 3.3, 3.4_

- [x] 4. Timer1 tick and Arduino-style `millis()` polling in AVR assembly, checked on simavr
  - Evidence: `test/assembly/timer_tick.S`, `test/assembly/tick_harness.cpp`; commit `fa3b636`. Eight deliberate breaks of the program were all reported (by hand, not automated).
  - _Requirements: 4.1, 4.2, 4.3, 4.4_

- [x] 5. Battery life estimate with the assumptions stated
  - Evidence: `test/simulations/battery_model.h`, `test/simulations/sim_battery.cpp`, `test/unit/test_supply_battery.cpp`, `test/plots/battery.csv`.
  - _Requirements: 6.1, 6.2_

## Outstanding

- [ ] 6. Replace polling with a Timer1 compare interrupt in the firmware
  - Why open: not implemented. The design is exercised in `test/assembly/timer_tick.S` only.
  - Notes: use Timer1 (free), do not touch Timer0, extend `test/mock/Arduino.h` with a timer mock, keep `make test` passing, and update `README.md`.
  - _Requirements: 5.1, 5.2_

- [ ] 7. Sleep between readings in the firmware
  - Why open: not implemented. Depends on task 6.
  - Notes: a DS18B20 conversion takes up to 750 ms, and the sleep must not cut it short.
  - _Requirements: 6.3_

- [ ] 8. Measure the real `loop()` pass time and rerun the model with it
  - Why open: the 0.5 to 10 ms range is an assumption.
  - _Requirements: 7.1_

- [ ] 9. Measure the real clock error of the board's resonator
  - Why open: all simulations assume exactly 16 MHz.
  - _Requirements: 7.2_

- [ ] 10. Measure the current drawn awake and asleep and compare with the battery estimate
  - Why open: all currents are assumed.
  - _Requirements: 7.3_
