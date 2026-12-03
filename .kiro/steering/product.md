---
inclusion: always
---

# Product context

## What the project is
A room temperature sensor for an Arduino Uno, plus the models, tests and tooling that surround it.

- **The build:** a DS18B20 digital temperature sensor read by an Uno (ATmega328P), shown in °C and °F on a 16x2 I2C LCD and on the serial port at 9600 baud. Code: `src/main.cpp` and `src/temperature.h`.
- **Host simulations (C++17):** an NTC thermistor path, ADC dithering, the 5 V supply, thermal lag and self-heating, timer arithmetic, polling versus interrupt sampling, and battery life with sleep. Code: `test/simulations/`. Results are written to `test/plots/` as CSV and SVG.
- **An AVR assembly learning environment:** ATmega328P programs run on the `simavr` simulator and checked against the C++ models. Code: `test/assembly/`.
- **Verification around all of it:** unit tests, regression checks, static analysis, documentation checks and CI, all behind `make`.

Repository name `dithered-iv-uno-sim`, GitHub user EMarc2023, MIT licence (`LICENSE`). Prepared for the Kiroween 2026 hackathon.

The full explanation, the diagrams and every result are in `README.md`. Read it before making claims about the project.

## Feature status
Use these three words exactly: **Implemented**, **Partially implemented**, **Planned**. A feature that exists only as a model or simulation is not implemented in the firmware.

| Feature | Status | What exists, and what does not |
|---|---|---|
| DS18B20 temperature firmware (read once a second, show °C and °F, handle sensor errors) | Implemented, host-tested | Compiled against mocks with `g++` and tested (`test/unit/test_firmware.cpp`). It has not been built with PlatformIO or run on a board in this environment (PlatformIO is not installed here) |
| Hardware-independent firmware logic (`src/temperature.h`) | Implemented | Unit tested |
| NTC thermistor path (divider, calibration curve, temperature from ADC counts) | Partially implemented | A C++ model, plots, and a simulator-verified integer assembly routine exist. There is no firmware for it and no wiring: the build uses the DS18B20 |
| ADC dithering (triangular ±1 LSB, 64 samples) | Partially implemented | A C++ model and a simulator-verified assembly routine exist. The analog dither hardware (PWM and RC network) has not been built or measured |
| Calibration | Partially implemented | The model curve, a lookup table generated from it, and a documented procedure exist. No thermistor has been calibrated against a reference |
| Sampling and timing | Partially implemented | The firmware polls `millis()`. A Timer1 tick (compare value 15624, prescaler 1024) is modelled and checked in assembly on the simulator, and is not in the firmware |
| Sleep and battery life | Planned | An estimate model exists (`sim_battery`). The firmware does not sleep |
| Supply, thermal and coupled-error models | Implemented as simulations | Every parameter is an assumption. Nothing was measured |
| AVR assembly environment (simavr) | Implemented | Three routines, a cycle-count check and a blink example, all verified on the simulator. Nothing has been flashed to a real chip |
| Tests, lint, format checks, CI | Implemented | `make test`, `make lint`, `make format-check`, GitHub Actions |

## Rules for anything written about this project
1. **Modelled is not measured.** Every simulation result must say it is modelled and name the assumptions. Do not present a simulated value as a measurement.
2. **Keep the two sensor paths apart.** The DS18B20 build is real. The NTC thermistor path is a simulation and an assembly exercise. Never describe the NTC path as part of the firmware.
3. **Say what was verified and how.** Name the check (a `make` target, a test, a harness) or say it was not verified. Untested commands (for example `avrdude` upload) must be labelled as not run.
4. **Do not change firmware behaviour unless asked.** `src/main.cpp` is the working application.
5. **Do not invent features.** If it is not in the repository, it is Planned or does not exist.

## Provenance of the `.kiro/` artefacts
The specs, steering files and hooks in `.kiro/` were written after the implementation, on 2026-12-03, by reading the repository. **They are retrospective documentation. The project was not built with Kiro's spec-driven workflow, and the specs did not drive the code.** Task checkboxes in the specs record what the repository already contains, with evidence, and what is still open.
