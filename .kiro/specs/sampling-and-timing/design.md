# Design Document: Sampling and timing

> **Retrospective document.** It describes the repository as it is on 2026-12-03. The firmware polls `millis()`; everything about timer interrupts and sleep is a model or a simulator test program.

## Overview
Four layers, each checking the one above:

| Layer | Where | Role |
|---|---|---|
| Firmware | `src/main.cpp` | the real behaviour: poll `millis()` once per pass |
| Arithmetic model | `test/simulations/timer_model.h`, `sim_timer.cpp` | which prescaler and compare value give a period |
| Sampling model | `test/simulations/sampling_model.h`, `sim_sampling.cpp` | polling against a Timer1 flag on a fake clock |
| Simulated hardware | `test/assembly/timer_tick.S`, `tick_harness.cpp` | the same ideas on an ATmega328P in simavr |
| Estimate | `test/simulations/battery_model.h`, `sim_battery.cpp` | battery life from an awake fraction |

## Firmware polling
`loop()` returns at once if `millis() - lastRead < 1000`. The unsigned subtraction is correct across the 32-bit wrap. One pass costs an assumed 0.5 to 10 ms (LCD writes and printing), so the next check happens up to one pass after the second is complete.

## Timer arithmetic (`timer::search`)
CTC mode: `period = prescaler x count / F_CPU` with `count = OCR + 1`, `F_CPU = 16 MHz` (assumed exact). The search tries every prescaler and every count (1..65536 for Timer1, 1..256 for Timer2), keeps the smallest `|error|`, and on a tie keeps the larger prescaler because the search is ascending.

Key results: 1 s is prescaler 1024 and `OCR1A` 15624 (16 MHz / 1024 = 15,625 Hz, so 15,625 counts); 1 kHz is prescaler 64 and `OCR1A` 249; 333.3 ms is `OCR1A` 20830 at prescaler 256 with an error of -12.0 ppm; 5 s is out of reach (best 4194.304 ms).

## Sampling model
`sampling::Passes` yields pass start times: each pass lasts a uniform random time in `[pass_min_ms, pass_max_ms]`, the same for passes that read and passes that do not. `runPolling` reads when `floor(start) - lastRead >= interval`. `runInterrupt` reads at the first pass that starts at or after tick k x interval; the latency does not move the next tick.

Results with the default parameters (seed 12345, 1000 readings): polling mean interval 1002.984 ms, sd 2.425 ms; interrupt mean 999.998 ms, sd 3.281 ms; polling drift 2981.3 ms after 999 intervals, interrupt drift -2.0 ms.

## Test program on the simulator (`timer_tick.S`)
One image, three modes chosen by the pins PD1:PD0 (the harness drives them like a jumper):

| Mode | Behaviour |
|---|---|
| 0, polling | Timer0 overflow interrupt keeps an Arduino-style `millis()` (+1 each 1.024 ms, plus 1 more each time a fraction of 3 per overflow reaches 125). The loop checks `millis() - last >= 1000` |
| 1, interrupt flag | Timer1 CTC (prescaler 1024, `OCR1A` 15624) interrupt sets a flag; the loop acts on it |
| 2, idle sleep | Timer1 interrupt only; the CPU sleeps |

In modes 0 and 1 each pass is a busy loop of 0.5 to 9.9 ms (an LFSR with a fixed seed picks `2000 + byte x 148` iterations of 4 cycles). A reading toggles PB5; the Timer1 interrupt toggles PB4. The harness timestamps every toggle with simavr's cycle counter. A vector table of 26 `jmp` entries sends Timer1 compare A (vector 11) and Timer0 overflow (vector 16) to their handlers and every other vector to a trap at byte address 0x68.

Results: mode 2, 20 interrupts exactly 16,000,000 cycles apart; mode 1, 15,999,999 to 16,000,001 cycles apart, worst drift 1 cycle, reading interval mean 999.98 ms (sd 3.18 ms), latency from interrupt to reading 3.44 ms mean; mode 0 over 60 intervals, mean 1002.89 ms, sd 2.43 ms, drift +173.4 ms against +169.2 ms from E[d^2] / (2 E[d]) - 0.5.

## Battery estimate
`battery::averageMa(awake, sleep, f, lcdLogic, backlight, backlightOn)` = `f x awake + (1 - f) x sleep + lcd`, and `battery::hours(capacity, ma)` = capacity / current. Assumed values are in `test/simulations/supply_model.h` and at the top of `sim_battery.cpp`. At f = 0.10: Uno board 33.0 mA (60.6 h) with the backlight off, bare chip 2.51 mA (798 h). The sleep currents are guesses.

## Limitations and error handling
- `millis()` wraps at about 49.7 days. The firmware's arithmetic handles it, the host tests do not exercise it, and the Arduino-style `millis()` in `timer_tick.S` is not run long enough to wrap.
- The clock is assumed exactly 16 MHz. The Uno's ceramic resonator is typically accurate to only about ±0.5 %.
- The pass-time distribution is an assumption copied into both the C++ model and the assembly program.
- simavr quirk: `sbi PINB, n` toggles other high pins too, so the markers use `out PINB, r16`. simavr's default sleep waits in real time, so the harness replaces it with a no-op.
- Interrupt response (4 cycles) and wake-up from sleep are datasheet values, not measured separately.

## Testing strategy
| What | Where | Command |
|---|---|---|
| Firmware timing | `test/unit/test_firmware.cpp` | `make test-cpp` |
| Timer search and limits | `test/unit/test_timer_model.cpp` | `make test-cpp` |
| Sampling model | `test/unit/test_sampling_model.cpp` | `make test-cpp` |
| Battery arithmetic | `test/unit/test_supply_battery.cpp` | `make test-cpp` |
| Published CSVs | `sim_timer`, `sim_sampling`, `sim_battery` | `make test-sims` |
| Timer1 and polling on simulated hardware | `test/assembly/tick_harness.cpp` | `make test-asm` (about 15 s) |
