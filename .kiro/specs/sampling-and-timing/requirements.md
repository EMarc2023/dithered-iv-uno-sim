# Requirements Document: Sampling and timing

> **Retrospective document.** Written on 2026-12-03 from the existing code, tests and `README.md`. The work was not built from this spec. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, with evidence. **The firmware polls `millis()`. It does not use a timer interrupt and does not sleep.** The Timer1 tick and sleep exist as models and as a test program on the simulator, not in the firmware.

## Introduction
The temperature is read once per second. This spec covers how that second is kept: the firmware's `millis()` polling, the arithmetic for hardware timer compare values, the comparison of polling with a Timer1 interrupt tick, the Arduino-style `millis()` re-implemented in assembly, and the battery-life estimate that sleeping would allow.

## Glossary
- **Polling:** the loop asks `millis() - lastRead >= 1000` on every pass.
- **Tick:** a Timer1 compare-match interrupt that sets a flag every second.
- **Pass:** one run of `loop()`. Its duration is an assumption (0.5 to 10 ms in the model).
- **CTC:** clear timer on compare match; the counter restarts at the compare value.
- **Drift:** the reading time minus (first reading time + k x 1000 ms).

## Requirements

### Requirement 1: One reading per second in the firmware
**User Story:** As a user, I want a reading every second, so that the display follows the room temperature.

#### Acceptance Criteria
1.1 THE SYSTEM SHALL start a read cycle whenever `millis() - lastRead` reaches 1000 ms, and set `lastRead` to `millis()` at that time. **[Implemented]** Evidence: `src/main.cpp`, tests `loop_reads_exactly_at_interval`, `loop_reads_once_per_interval`.

1.2 THE SYSTEM SHALL accept that polling makes each interval 1000 ms plus the wait for the next pass, so the second drifts late. **[Implemented]** (accepted behaviour, quantified in requirement 3) Evidence: `test/simulations/sim_sampling.cpp`.

### Requirement 2: Timer compare arithmetic
**User Story:** As a learner, I want to know which prescaler and compare value give a target period, so that I can configure a hardware timer correctly.

#### Acceptance Criteria
2.1 THE SYSTEM SHALL compute, for the 16-bit Timer1 (prescalers 1, 8, 64, 256, 1024) and the 8-bit Timer2 (prescalers 1, 8, 32, 64, 128, 256, 1024), the setting with the smallest error for a target period at 16 MHz, and prefer the larger prescaler on a tie. **[Implemented]** Evidence: `test/simulations/timer_model.h`, `test/simulations/sim_timer.cpp`, tests `ties_go_to_the_larger_prescaler`, `search_error_is_never_worse_than_any_single_choice`, `period_equals_prescaler_times_count_over_fcpu`.

2.2 THE SYSTEM SHALL give 1 s as prescaler 1024 with OCR1A = 15624 (exact), and 1 ms as prescaler 64 with OCR1A = 249 (exact). **[Implemented]** Evidence: tests `timer1_one_second_is_prescaler_1024_ocr_15624`, `timer1_one_millisecond_is_prescaler_64_ocr_249`; `sim_timer` exits non-zero if these checks fail.

2.3 THE SYSTEM SHALL report the limits: Timer1 reaches 4.194 s at most, Timer2 16.384 ms, and a target of 5 s is not reachable. **[Implemented]** Evidence: tests `target_longer_than_timer1_reaches_its_maximum`, `timer2_cannot_make_one_second`, `target_shorter_than_one_cycle_reaches_the_minimum`.

2.4 THE SYSTEM SHALL leave Timer0 out of the search, because the Arduino core uses it for `millis()` and `delay()`. **[Implemented]** Evidence: `test/simulations/sim_timer.cpp` (header comment), `README.md`.

### Requirement 3: Polling versus interrupt, modelled
**User Story:** As a learner, I want to see how much a polled second drifts compared with an interrupt-driven second, so that I can decide whether the change is worth making.

#### Acceptance Criteria
3.1 THE SYSTEM SHALL simulate 1000 readings per method with a fake clock and a random pass time uniform from 0.5 to 10 ms (an assumption), fixed seed 12345. **[Implemented]** Evidence: `test/simulations/sampling_model.h`, `test/simulations/sim_sampling.cpp`, tests `passes_are_reproducible_for_a_seed`, `different_seed_gives_different_samples`.

3.2 THE SYSTEM SHALL show that polling falls behind steadily (modelled: mean interval 1002.984 ms, 2981.3 ms of drift after 999 intervals) and that the interrupt method does not accumulate drift (mean 999.998 ms, drift -2.0 ms, bounded by one pass). **[Implemented]** Evidence: `test/plots/sampling.csv`, `README.md` ("Polling vs interrupt"), tests `polling_drifts_late_by_more_than_the_interrupt_method`, `interrupt_reading_k_follows_its_tick_by_less_than_one_pass`.

3.3 THE SYSTEM SHALL explain the expected polling excess as E[d^2] / (2 E[d]) minus 0.5 ms and check the simulated mean against it. **[Implemented]** Evidence: test `polling_mean_interval_matches_the_renewal_estimate`, `README.md`.

3.4 THE SYSTEM SHALL state that the interrupt method's interval spread is larger (sd 3.3 ms against 2.4 ms), and that its gain is the absence of drift. **[Implemented]** Evidence: `README.md`.

### Requirement 4: Timer1 tick verified on simulated hardware
**User Story:** As a learner of AVR assembly, I want the Timer1 tick run on the chip's own timer model, so that the arithmetic is checked in cycles.

#### Acceptance Criteria
4.1 WHILE the CPU is in idle sleep, THE SYSTEM SHALL produce Timer1 compare interrupts exactly 16,000,000 CPU cycles apart (1024 x 15625). **[Implemented]** (on the simulator) Evidence: `test/assembly/timer_tick.S` mode 2, `test/assembly/tick_harness.cpp`.

4.2 WHILE the main loop is busy, THE SYSTEM SHALL keep interrupt-to-interrupt jitter at or below 16 cycles (measured: 2) and the drift from an ideal 1 s clock at or below 16 cycles (measured: 1). **[Implemented]** Evidence: `test/assembly/tick_harness.cpp`.

4.3 THE SYSTEM SHALL run a polling loop on a `millis()` kept the way the Arduino core does it, and obtain mean interval, spread and drift consistent with the C++ model and with the formula in 3.3 (measured over 60 intervals: mean 1002.89 ms, sd 2.43 ms, drift +173.4 ms against +169.2 ms predicted). **[Implemented]** Evidence: `test/assembly/timer_tick.S` mode 0, `test/assembly/tick_harness.cpp`.

4.4 THE SYSTEM SHALL fail the check on an unexpected interrupt (all unused vectors jump to a trap). **[Implemented]** Evidence: `test/assembly/timer_tick.S`, `test/assembly/tick_harness.cpp`.

### Requirement 5: Timer tick in the firmware
**User Story:** As a user, I want the second kept by a timer so that readings do not drift.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL use a Timer1 compare interrupt to trigger each reading in `src/main.cpp`. **[Planned]** Not implemented. It would use Timer1, which is free in this build, and must not touch Timer0 (needed by `millis()` and `delay()`).

5.2 WHEN the tick replaces polling, THE SYSTEM SHALL keep the host tests passing, with the mocks extended for the timer. **[Planned]** Not started.

### Requirement 6: Sleep and battery life
**User Story:** As a battery user, I want an estimate of how long the device would run if it slept between readings.

#### Acceptance Criteria
6.1 THE SYSTEM SHALL estimate battery life as capacity divided by average current, where average current is f x awake + (1 - f) x asleep + LCD, using stated assumed currents (2000 mAh, Uno 45 mA awake, 30 mA asleep, bare chip 10 mA and 6 µA, LCD logic 1.5 mA, backlight 20 mA). **[Implemented]** (as an estimate, not a measurement) Evidence: `test/simulations/battery_model.h`, `test/simulations/sim_battery.cpp`, tests `battery_no_sleep_baseline_is_46_5_and_66_5_ma`, `battery_average_is_linear_in_duty_cycle`, `battery_life_grows_as_the_awake_fraction_shrinks`.

6.2 THE SYSTEM SHALL state that the firmware does not sleep and that the sleep currents are guesses. **[Implemented]** Evidence: `README.md` ("Battery life with sleep").

6.3 WHILE waiting between readings, THE SYSTEM SHALL sleep the ATmega328P. **[Planned]** Not implemented. Idle sleep with a Timer1 interrupt is exercised only in the simulator test program (`test/assembly/timer_tick.S` mode 2).

### Requirement 7: Timing on real hardware
**User Story:** As the owner, I want the assumed numbers replaced by measured ones.

#### Acceptance Criteria
7.1 THE SYSTEM SHALL have the real `loop()` pass time measured (the model assumes 0.5 to 10 ms) and the model rerun with it. **[Planned]** Not done.

7.2 THE SYSTEM SHALL have the real clock error measured. The Uno uses a ceramic resonator, typically accurate to about ±0.5 %, and every simulation assumes exactly 16 MHz. **[Planned]** Not done.

7.3 THE SYSTEM SHALL have the current drawn awake and asleep measured and compared with the battery estimate. **[Planned]** Not done.
