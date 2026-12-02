# Implementation Plan: Project overview

> **Retrospective document.** Written on 2026-12-03. Checked tasks record milestones that already exist in the repository, with the commit that introduced them (see `git log`). Unchecked tasks are open and not committed to. The work was not planned in this form beforehand.

## Completed milestones

- [x] 1. Firmware, host simulations, plots and README (first commit)
  - Evidence: `src/main.cpp`, `test/simulations/sim_analog.cpp`, `test/simulations/sim_supply.cpp`, `test/plots/`; commit `6018a5b`.
  - _Requirements: 1.1, 1.2, 2.1, 3.1, 4.1, 4.2, 4.3, 4.4_

- [x] 2. Separate the DS18B20 build from the NTC path in the text, and add the NTC calibration curve
  - Evidence: `README.md`; commits `377968c`, `8e9c431`.
  - _Requirements: 7.2_

- [x] 3. Unit tests, lint, formatting and the Makefile; pure logic extracted into `src/temperature.h`
  - Evidence: `Makefile`, `test/unit/`, `src/temperature.h`; commit `9922144`.
  - _Requirements: 6.1_

- [x] 4. MIT licence, CI, pinned tools with `uv`, `make doctor`
  - Evidence: `LICENSE`, `.github/workflows/ci.yml`, `pyproject.toml`; commits `317b39d`, `aa864bc`.
  - _Requirements: 7.4_

- [x] 5. Shared model headers with unit tests, simulation regression and wider lint; then the `test/` reorganisation into `test/simulations/` and `test/plotting-tools/` with READMEs
  - Evidence: `test/simulations/`, `test/plotting-tools/`; commits `36d517c`, `92c6c59`.
  - _Requirements: 7.3_

- [x] 6. AVR assembly environment: NTC lookup, dithered ADC reading, Timer1 tick, clock-cycle checks, blink example
  - Evidence: `test/assembly/`; commits `8fbab2a`, `52253cc`, `fa3b636`, `4da2b5a`.
  - _Requirements: 5.1_

- [x] 7. Document the ATmega328P: pins, memory map, 42 registers with widths, clock note, workflow commands, diagrams
  - Evidence: `README.md` ("The microcontroller: ATmega328P"), `test/unit/test_docs.py`; commit `4da2b5a`.
  - _Requirements: 7.1, 7.3_

- [x] 8. Kiro steering, retrospective specs, hooks and scripts
  - Evidence: `.kiro/`, `test/unit/test_kiro_artifacts.py`.
  - _Requirements: 8.1_

## Outstanding (cross-cutting)

- [ ] 9. Build and run the firmware on a real Uno, and compare with a reference thermometer
  - Why open: nothing has run on hardware. See `.kiro/specs/temperature-measurement/tasks.md` tasks 5 and 6.
  - _Requirements: 1.1_

- [ ] 10. Decide whether the NTC path becomes real firmware and hardware, and if so calibrate it
  - Why open: undecided. See `.kiro/specs/analog-sensing/tasks.md`.
  - _Requirements: 2.2_

- [ ] 11. Decide whether the firmware adopts a Timer1 tick and sleep
  - Why open: undecided. See `.kiro/specs/sampling-and-timing/tasks.md`.
  - _Requirements: 3.2_

- [ ] 12. Replace assumed model parameters with measured ones
  - Why open: currents, resistances, heat capacities, pass times and clock error are all assumed.
  - _Requirements: 4.5_

- [ ] 13. Run an assembly program on a real Uno
  - Why open: not done. See `.kiro/specs/avr-assembly-environment/tasks.md` task 9.
  - _Requirements: 5.2_

- [ ] 14. Observe the Kiro hooks firing in a new session
  - Why open: hooks load at session start. See `.kiro/specs/verification-and-tooling/tasks.md` task 10.
  - _Requirements: 8.2_

## Status board
| Spec | Requirements | Open tasks | Not implemented in the firmware or on hardware |
|---|---|---|---|
| `temperature-measurement` | 8 | 4 | build with PlatformIO, hardware check, millis wrap test, sleep |
| `analog-sensing` | 8 | 6 | NTC in firmware, calibration tool and measurement, dither hardware, ADC characterisation |
| `sampling-and-timing` | 7 | 5 | Timer1 tick and sleep in firmware, pass-time, clock and current measurements |
| `avr-assembly-environment` | 7 | 4 | interrupt timing, upload to a board, more routines, automated break checks |
| `verification-and-tooling` | 10 | 4 | hooks seen live, automated break checks, PlatformIO in CI, gnuplot run |
