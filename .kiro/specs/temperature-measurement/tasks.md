# Implementation Plan: Temperature measurement (DS18B20 firmware)

> **Retrospective document.** Written on 2026-12-03. Checked tasks record work that already exists in the repository, with evidence. Unchecked tasks are open. The work was not planned in this form beforehand.

## Completed

- [x] 1. DS18B20 sketch: periodic non-blocking read, serial and LCD output, error handling
  - Evidence: `src/main.cpp`; commit `6018a5b` (first commit).
  - _Requirements: 1.1, 1.2, 1.3, 1.4, 2.1, 2.2, 3.1, 3.2, 3.4, 4.1, 6.1_

- [x] 2. Extract pure logic into `src/temperature.h` without changing behaviour
  - Evidence: `src/temperature.h`; commit `9922144`. The output of `test/simulations/sim.cpp` was identical before and after.
  - _Requirements: 5.1, 3.3, 2.6_

- [x] 3. Host mocks and end-to-end firmware tests
  - Evidence: `test/mock/`, `test/unit/test_firmware.cpp`, `test/unit/check.h`.
  - _Requirements: 5.2, 2.3, 2.4, 2.5_

- [x] 4. Unit tests for the formatting helpers, including buffer limits
  - Evidence: `test/unit/test_temperature.cpp`. Verified by breaking the code on purpose (wrong sentinel, wrong Fahrenheit offset, wrong padding width); every break failed a test. That check was done by hand and is not automated.
  - _Requirements: 5.3_

## Outstanding

- [ ] 5. Build the firmware with PlatformIO and fix anything that fails
  - Why open: PlatformIO is not installed in the development environment, so `pio run` has never been run here.
  - Done when: `pio run` succeeds for `[env:uno]` and the result is recorded in `README.md`.
  - _Requirements: 7.1_

- [ ] 6. Run on a real Uno with a DS18B20, a 4.7 kΩ pull-up and an LCD, and compare with a reference thermometer
  - Why open: no hardware measurement exists in the repository.
  - Done when: readings over a range of temperatures are recorded with the reference values and the difference is within ±0.5 °C, or the difference is reported.
  - _Requirements: 7.2_

- [ ] 7. Verify the 32-bit `millis()` wrap
  - Why open: the host mock uses a 64-bit `unsigned long`.
  - Done when: a test uses a 32-bit clock type (or `uint32_t` arithmetic) and crosses the wrap, or the board is run past 49.7 days.
  - _Requirements: 7.3_

- [ ] 8. Sleep between readings
  - Why open: not implemented; the sketch busy-polls. Depends on the Timer1 tick task in `.kiro/specs/sampling-and-timing/tasks.md`.
  - Done when: the firmware sleeps, the tests still pass, and the battery estimate is checked against a current measurement.
  - _Requirements: 8.1_
