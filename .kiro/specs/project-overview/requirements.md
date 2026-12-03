# Requirements Document: Project overview

> **Retrospective document.** Written on 2026-12-03 from the existing repository, after the work was done. The project was built step by step in conversation with Kiro, not through Kiro's spec-driven workflow, and this spec did not drive the code. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, with evidence. Detail for each area is in its own spec: `.kiro/specs/temperature-measurement/`, `.kiro/specs/analog-sensing/`, `.kiro/specs/sampling-and-timing/`, `.kiro/specs/avr-assembly-environment/`, `.kiro/specs/verification-and-tooling/`.

## Introduction
`dithered-iv-uno-sim` is a room temperature sensor for an Arduino Uno (DS18B20, 16x2 I2C LCD, serial output), surrounded by host-side simulations of the analog and power side of such a device, an AVR assembly environment that runs on the `simavr` simulator, and the tests, lint and CI that check all of it. The name refers to the ADC input-voltage to output-code characteristic ("IV") that dithering improves.

## Glossary
- **The build:** the DS18B20 firmware in `src/`. It is the only part meant to run on a board.
- **The analog path:** the NTC thermistor chain and ADC dithering. A model and an assembly exercise, not a build.
- **Modelled, simulated, measured:** modelled is a calculation from assumed values; simulated is a program run on a host or on simavr; measured would be a reading from a real device. **Nothing in this repository is measured.**
- **simavr:** the AVR simulator used for the assembly programs.

## Requirements

### Requirement 1: A working room temperature sensor
**User Story:** As a user, I want an Uno that shows the room temperature, so that I can read it at a glance.

#### Acceptance Criteria
1.1 THE SYSTEM SHALL read a DS18B20 once per second and show °C and °F on a 16x2 I2C LCD and on the serial port at 9600 baud. **[Partially implemented]** The firmware is complete and tested on the host against mocks. It has not been built with PlatformIO or run on a board here. Evidence: `src/main.cpp`, `test/unit/test_firmware.cpp`. Detail: `.kiro/specs/temperature-measurement/`.

1.2 WHEN the sensor is missing or has not produced a value, THE SYSTEM SHALL say so on the display and the serial port. **[Implemented]** Evidence: `src/temperature.h`, test `disconnected_sensor_shows_error`.

### Requirement 2: Study of the analog path
**User Story:** As a learner, I want to understand how an NTC thermistor, the ADC and dithering behave, with the numbers shown.

#### Acceptance Criteria
2.1 THE SYSTEM SHALL model the NTC chain, publish its calibration curve, and quantify what ADC dithering gains and costs. **[Implemented]** (as models, plots and tables) Evidence: `test/simulations/sim_analog.cpp`, `test/simulations/sim_dither.cpp`, `README.md`. Detail: `.kiro/specs/analog-sensing/`.

2.2 THE SYSTEM SHALL read an NTC thermistor in the firmware and be calibrated against a real one. **[Planned]** Not implemented; no thermistor has been measured.

### Requirement 3: Study of sampling, timing and power
**User Story:** As a learner, I want to know how a polled second drifts, how a timer fixes it, and what sleeping would save.

#### Acceptance Criteria
3.1 THE SYSTEM SHALL model timer compare values, polling against interrupt sampling and battery life with sleep, and check the timer behaviour on simulated hardware. **[Implemented]** (as models and simulator programs) Evidence: `test/simulations/sim_timer.cpp`, `sim_sampling.cpp`, `sim_battery.cpp`, `test/assembly/timer_tick.S`. Detail: `.kiro/specs/sampling-and-timing/`.

3.2 THE SYSTEM SHALL use a timer interrupt and sleep in the firmware. **[Planned]** Not implemented. The firmware polls `millis()` and never sleeps.

### Requirement 4: Models of the supply and of heat
**User Story:** As a learner, I want to see how the 5 V rail, thermal lag and self-heating affect a reading.

#### Acceptance Criteria
4.1 THE SYSTEM SHALL model the static 5 V rail current and voltage for six load cases (backlight, DS18B20 conversion, bus low). **[Implemented]** (assumed values) Evidence: `test/simulations/supply_model.h`, `test/simulations/sim_supply.cpp`, test `supply_idle_case_matches_documented_46_5_ma`.

4.2 THE SYSTEM SHALL model power-up ringing and the rail's response to a load step for three decoupling capacitors with a series RLC and a fixed-step RK4 integrator, and check it against the analytic overshoot and peak time. **[Implemented]** Evidence: `test/simulations/models.h`, `test/simulations/sim_transient_supply.cpp`, tests `rail_no_load_overshoot_matches_the_underdamped_formula`, `rail_first_peak_occurs_near_pi_over_damped_frequency`, `larger_capacitor_gives_a_smaller_load_step_dip`.

4.3 THE SYSTEM SHALL model the thermal lag of a bare TO-92 package and a probe, and the self-heating of the DS18B20, with a lumped RC chain, and check the integrator against the exact solution. **[Implemented]** Evidence: `test/simulations/models.h`, `test/simulations/sim_thermal.cpp`, tests `single_rc_reaches_63_percent_at_one_time_constant`, `chain_self_heating_settles_at_power_times_total_resistance`, `chain_total_resistance_and_elmore_time_constant`.

4.4 THE SYSTEM SHALL combine the rail, the thermal chain and the ADC into one error budget per sensor. **[Implemented]** Evidence: `test/simulations/sim_coupled.cpp`.

4.5 THE SYSTEM SHALL have its assumed currents, resistances and heat capacities replaced by measured ones. **[Planned]** Not done: every parameter is an assumption.

### Requirement 5: AVR assembly learning environment
**User Story:** As a learner, I want to write assembly for the Uno's chip and check it on a simulator.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL provide assembly programs for the ATmega328P, run on simavr and checked against C++ references, with the chip's pins, memory map, registers and clock documented. **[Implemented]** Evidence: `test/assembly/`, `README.md` ("The microcontroller: ATmega328P"). Detail: `.kiro/specs/avr-assembly-environment/`.

5.2 THE SYSTEM SHALL run an assembly program on a real Uno. **[Planned]** Not done.

### Requirement 6: Reproducible verification
**User Story:** As a maintainer, I want every claim backed by a command anyone can run.

#### Acceptance Criteria
6.1 THE SYSTEM SHALL check the project with `make test`, `make lint` and `make format-check`, locally and in GitHub Actions, using pinned tools. **[Implemented]** Evidence: `Makefile`, `.github/workflows/ci.yml`, `uv.lock`. Detail: `.kiro/specs/verification-and-tooling/`.

### Requirement 7: Honest documentation
**User Story:** As a reader, I want to know what is real, what is simulated and what was not run.

#### Acceptance Criteria
7.1 THE SYSTEM SHALL label every result as modelled or simulated and state its assumptions. **[Implemented]** Evidence: `README.md`, `test/assembly/README.md`, `test/simulations/README.md`.

7.2 THE SYSTEM SHALL keep the DS18B20 build and the NTC thermistor path separate in the text and the diagrams. **[Implemented]** Evidence: `README.md` ("Two separate sensor paths").

7.3 THE SYSTEM SHALL explain the wiring, the schematic, the block diagram, the ADC and the clock with diagrams and tables. **[Implemented]** Evidence: `README.md`.

7.4 THE SYSTEM SHALL be licensed under MIT. **[Implemented]** Evidence: `LICENSE`.

### Requirement 8: Kiro artefacts for the hackathon
**User Story:** As a participant in the Kiroween 2026 hackathon, I want the project's context, specs and automations under `.kiro/`.

#### Acceptance Criteria
8.1 THE SYSTEM SHALL provide steering files, specs and hooks under `.kiro/` that describe the project as it is, and mark the specs as retrospective. **[Implemented]** Evidence: `.kiro/README.md`, `.kiro/steering/product.md`, `.kiro/specs/`, `.kiro/hooks/`.

8.2 THE SYSTEM SHALL have the hooks observed firing in a live session. **[Planned]** Not observed yet; see `.kiro/specs/verification-and-tooling/requirements.md` criterion 8.4.
