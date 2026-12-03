# AVR assembly on simavr

Assembly routines for the ATmega328P (the Uno's chip), run on the `simavr` simulator and checked against the C++ models of this project. The goal is to validate the models: if the integer routine that would run on the chip disagrees with the floating point model, one of them is wrong.

For the chip's pins, memories, registers (with their widths), clock and the commands to assemble and run a program, see [The microcontroller: ATmega328P](../../README.md#the-microcontroller-atmega328p) in the top-level README.

Nothing here is flashed to a real chip. The firmware in `../../src/` is unchanged and does not use these routines. Results come from a simulator, so cycle counts and timing are simulated, not measured on hardware.

## Status

| Step | Routine | State |
|---|---|---|
| B | NTC thermistor temperature from an ADC code (`ntc_lookup.S`) | done, verified for all 1024 codes |
| A | ADC oversampling (64 samples) with LFSR dither (`adc_oversample.S`) | done, checked against the C++ reference and the README's dither results |
| C | Timer1 1 Hz tick (compare value 15624, prescaler 1024) against `millis()` polling (`timer_tick.S`) | done, checked against `sim_timer` and `sim_sampling` |
| - | Clock cycles per instruction (`instr_timing.S`) and a counted-loop example (`blink.S`) | done, checked against the datasheet counts and a hand-worked formula |

## Files

| File | Role |
|---|---|
| `ntc_lookup.S` | The routine, in AVR assembly. `int16_t ntc_lookup(uint16_t code)` follows the avr-gcc calling convention. |
| `ntc_test_stub.S` | Test entry point, linked first so it sits at flash address 0. It calls `ntc_lookup` and then spins. |
| `ntc_table.inc` | Lookup table and constants for the assembler. Generated, do not edit. |
| `ntc_table.h` | The same table for C++. Generated, do not edit. |
| `gen_ntc_table.cpp` | Generates both table files from `../simulations/analog_models.h`, so the table follows the project's NTC model. |
| `ntc_fixed.h` | C++ reference of the same integer algorithm. The assembly must return exactly the same value for every code. |
| `ntc_harness.cpp` | The simavr harness for `ntc_lookup`: runs the routine for every ADC code and compares. |
| `adc_oversample.S` | 64-sample ADC oversampling with LFSR dither on Timer0 PWM, in AVR assembly. |
| `adc_test_stub.S` | Test entry points for it (`adc_init` at address 0, `adc_oversample64` at address 6). |
| `adc_oversample_ref.h` | C++ reference: the LFSR, the dither values and the 64-sample sum. |
| `adc_harness.cpp` | The simavr harness for `adc_oversample64`: models the analog side, then checks results and statistics. |
| `timer_tick.S` | A complete program with its own interrupt vector table: Timer1 1 Hz tick and Arduino-style `millis()` polling, three modes chosen by pins PD1:PD0. |
| `tick_harness.cpp` | The simavr harness for it: drives the mode pins, timestamps the markers the program toggles, and compares with `sim_timer` and `sim_sampling`. |
| `blink.S` | The smallest complete program (22 bytes): toggles PB5 with counted delay loops. Its period is worked out by hand in the file. |
| `instr_timing.S` | One 8-byte block per instruction, so the harness can run each instruction alone and count its cycles. |
| `cycles_harness.cpp` | The simavr harness for the two programs above. |

## NTC lookup (step B)

The NTC sits in the divider 5 V, NTC, A0, 10 kΩ, GND (see `../simulations/analog_models.h`). The routine turns the 10-bit ADC code into a temperature with no floating point:

- Output: signed 16-bit value in units of 1/16 °C, the DS18B20 12-bit format. 25 °C is 400. A code outside the supported range returns `0x8000`.
- Supported range: -40 to 125 °C, which is ADC codes 25 to 989.
- Method: a table with one node every 16 ADC codes (62 entries, 124 bytes of flash), then linear interpolation: `T = table[node] + ((delta * frac + 8) >> 4)`, where `node = code >> 4` and `frac = code & 15`. The table rises with the code, so `delta` is never negative and unsigned arithmetic is exact. The generator refuses to write a table that does not rise.
- Size and speed: the program image is 232 bytes including the table and the test stub. A call takes a constant 66 cycles, which is 4.1 µs at 16 MHz, CALL and RET included. The time does not depend on the input.

### What is verified

1. **Assembly against the C++ reference** (`make test-asm`): for each of the 1024 codes, the harness runs the routine on a simulated ATmega328P and requires the same result as `ntc_fixed.h`. Result: 0 mismatches.
2. **Calling convention:** after every call, `r2` to `r17`, `r28`, `r29` and the stack pointer are unchanged and `r1` is zero. Result: 0 violations.
3. **Reference against the floating point model** (`../unit/test_ntc_fixed.cpp`, part of `make test-cpp`): the integer result is compared with `ntcTemperatureFromCode` in `analog_models.h`.

| Temperature range | Codes | Largest error |
|---|---|---|
| -10 to 50 °C (range used in the README) | 150 to 754 | 0.068 °C |
| -20 to 85 °C | 89 to 924 | 0.15 °C |
| -40 to 125 °C | 25 to 989 | 1.0 °C, at the hot end only |

At the hot end one ADC code is already 1.17 °C, so the ADC step is larger than the table error there.

4. **Table freshness** (`make test-tables`): the committed `ntc_table.inc` and `ntc_table.h` must equal what the generator writes today.

The harness was also tested by breaking the assembly on purpose (wrong rounding term, missing final `clr r1`, a clobbered callee-saved register, one shift too few, a wrong table offset, an off-by-one range check, a dropped multiply). Each of these was reported.

## ADC oversampling with dither (step A)

This is the dither of the top-level README ("Result" and "Dither details") as code the chip could run.

- **Hardware assumed, not built:** the sensor divider on ADC0 (AVCC reference, ADC clock 125 kHz). The dither is the Timer0 PWM output OC0A (PD6) through an RC filter and a resistor into the ADC0 node. It is scaled so that `OCR0A = 128` adds nothing and a change of 128 counts adds 1 LSB (4.88 mV) at the ADC input. That scale is an assumption of the harness, not a measured value.
- **Dither signal:** for each sample the routine advances a 16-bit Galois LFSR (taps `0xB400`, seed `0xACE1`) 8 steps for each of two uniform 7-bit values `b1` and `b2`, and sets `OCR0A = b1 + b2 + 1`. That is 1 to 255 with mean 128: the sum of two uniform values, so triangular, peak ±1 LSB. The 8 steps between values stop successive values from being shifted copies of each other.
- **Reading:** 64 conversions, summed in 16 bits. The largest sum is 64 × 1023 = 65472, so it cannot overflow. The result is the average times 64 (6 fractional bits). `adc_oversample64(0)` runs the same loop without dither.
- **Size:** 150 bytes of flash and 2 bytes of RAM (the LFSR state) for the routine and its test stub.

### What is verified

Run on a sweep of 401 inputs, 8 LSB wide in 0.02 LSB steps, the same sweep as `../simulations/sim_dither.cpp`, each read without and with dither:

1. **Assembly against the C++ reference:** every sum and every `OCR0A` value of every reading equals `adc_oversample_ref.h`. The sequence includes the LFSR state carried between calls. Result: 0 mismatches.
2. **Error of the 64-sample average**, in LSB (recovered minus true input):

| Case | rms error | Largest error |
|---|---|---|
| No dither, assembly | 0.2886 | 0.5000 |
| README (`sim_dither`), no dither | 0.2886 | 0.5000 |
| LFSR dither, assembly | 0.0651 | 0.2381 |
| Triangular dither, project C++ model (this sweep) | 0.0598 | 0.2063 |
| README (`sim_dither`), dither | 0.0598 | 0.2062 |

The undithered staircase matches exactly. The dithered results differ because they use different random numbers. Theory for ±1 LSB triangular dither and 64 samples gives 0.0625 (per-sample error 0.5 LSB rms divided by √64). A 401-point sweep varies by about 3.5% of that from run to run, and both results are within about 1.2 standard deviations of it.

3. **The dither signal the assembly produces** (25,664 samples): mean +0.001 LSB, rms 0.408 LSB (expected 0.408 for ±1 LSB triangular), peak 0.992 LSB, 74.4% of values inside ±0.5 LSB (expected 75%), lag-1 autocorrelation -0.004.
4. **Time per reading, simulated:** 107,928 cycles (6.75 ms) without dither and 116,308 cycles (7.27 ms) with it. One conversion is 13 ADC clocks × 128 = 1664 CPU cycles, and the rest is the loop. The LFSR dither costs 131 cycles (8.2 µs) per sample, 7.8% more time. This agrees with the README's "about 6.7 ms of ADC time" for 64 conversions.

The harness was also checked by breaking the assembly on purpose (wrong LFSR taps, a missing `inc`, the high byte of the sum not added, 63 samples, the LFSR state not saved, an 8-bit second value, one LFSR step instead of eight, the dither flag ignored, dither never applied). Each of these made checks fail. One change was not detected: reading `ADCH` before `ADCL`. It gives the same result when one conversion is polled at a time, because no new conversion can finish between the two reads. The code keeps the datasheet order (`ADCL` first).

### How the analog side is modelled

The harness plays the analog circuit, because simavr has none. At the start of every ADC conversion it reads `OCR0A`, adds the dither offset to the sensor voltage, converts with the project's ADC model (`analog::adcCode`, round to nearest, 1024 steps), and feeds simavr the millivolt value that makes simavr return exactly that code. simavr's own ADC arithmetic is bypassed (see "Limits" below).

Not modelled: the PWM ripple, the RC filter settling time, `OCR0A` double buffering in fast PWM, ADC noise and nonlinearity. A real build would need the dither amplitude and filter set and checked on a bench.

## Timer1 tick and millis() polling (step C)

`timer_tick.S` is a whole program (vector table, interrupt handlers, main loop), not a function. It reads its mode once at start from pins PD1:PD0, which the harness drives like a jumper:

| Mode | What runs |
|---|---|
| 0, polling | Timer0 overflow interrupt keeps `millis()` the way the Arduino core does (`wiring.c`): every 1.024 ms add 1, add 3 to a fraction, and when the fraction reaches 125 subtract 125 and add 1 more. The main loop asks `millis() - last >= 1000`, as `src/main.cpp` does. |
| 1, interrupt flag | Timer1 in CTC mode (prescaler 1024, `OCR1A` = 15624) interrupts every 16,000,000 cycles and sets a flag. The main loop acts when it sees the flag. |
| 2, idle sleep | Timer1 interrupt only, with the CPU in idle sleep. This measures the timer alone, with no instruction-latency jitter. |

In modes 0 and 1 the main loop mimics `loop()`: check whether it is time to read, then do a pass of busy work of 0.5 to 9.9 ms at random (a seeded LFSR), then repeat. That range is an assumption copied from `sim_sampling`, not a measurement. A reading toggles pin PB5 and the Timer1 interrupt toggles PB4, so the harness can timestamp both exactly. The program is 478 bytes of flash and 10 bytes of RAM.

### What is verified

Mode 2, 20 interrupts with the CPU asleep:
- Every interval is exactly **16,000,000 cycles** (1024 × 15625). This is the arithmetic of `sim_timer` (prescaler 1024, `OCR1A` 15624, error 0.000 ppm) observed on simulated hardware.

Mode 1, 60 intervals with the busy loop running:
- Interrupt-to-interrupt intervals are 15,999,999 to 16,000,001 cycles: the jitter from the instruction that was running is 2 cycles. The worst drift from an ideal 1 s clock is 1 cycle. No drift accumulates.
- Reading interval: mean 999.98 ms, sd 3.18 ms, worst drift 7.6 ms (less than one pass). The C++ model with the same pass times gives mean 1000.01 ms and sd 3.56 ms.
- Latency from interrupt to the reading: mean 3.44 ms, range 0.02 to 8.86 ms. The formula E[d²] / (2 E[d]) for the pass time gives 3.32 ms.

Mode 0, 60 intervals with the busy loop running:

| | Mean interval | sd | Drift after 60 intervals |
|---|---|---|---|
| Assembly with Arduino-style `millis()` | 1002.89 ms | 2.43 ms | +173.4 ms |
| C++ model (`sampling_model.h`), same pass times | 1002.69 ms | 2.50 ms | |
| Formula 1000 + E[d²] / (2 E[d]) - 0.5 | 1002.82 ms | | +169.2 ms |

So polling falls behind by about 2.9 ms per second, and the model's assumption that `millis()` behaves like a whole-millisecond clock holds. The shortest polling interval was 999.27 ms.

The harness fails on any unexpected interrupt (the unused vectors all jump to a trap at byte address 0x68). It was checked by breaking the program on purpose: `OCR1A` off by one, prescaler 256, no CTC mode, a wrong fractional increment in `millis()`, an inverted polling test, an interrupt that does not set its flag, the Timer1 vector pointing at the trap, and interrupts blocked for 3000 cycles in the main loop. Each made checks fail.

### Findings about the tools

- **simavr and `sbi` on a pin register:** `sbi PINB, 5` toggled PB5 and also toggled PB4 when PB4 was high. The datasheet says a write to a `PINx` bit toggles only that bit, and `sbi` is the recommended way to do it, so this looks like a simavr difference from the chip (it seems to read the pin levels and write them back). The program uses `out PINB, r16` instead, which writes exactly the bit wanted and works on both.
- **Real-time sleep:** simavr's default sleep callback waits in real time while the CPU sleeps. The harness replaces it with a function that returns at once.

## Clock cycles and the blink example

`instr_timing.S` holds one 8-byte block per instruction, and `cycles_harness.cpp` runs exactly one instruction of each kind (setting registers and flags first where the instruction needs them) and reads simavr's cycle counter. 37 cases covering 34 instructions (branches and skips are tested taken and not taken) all cost the datasheet number of cycles. The table is in the top-level README under "Clock and clock cycles". The harness also checks the first opcode word of every block, so a block that is out of order is reported.

`blink.S` toggles PB5 with nothing but counted loops, and the comment at the top works out its period by hand: `128 x N + 132` cycles for 32 passes of an inner loop of `N` iterations, which is 8,000,132 cycles = 500.00825 ms for `N` = 62500. The harness measures five toggles and requires exactly that interval. Changing the program without redoing the arithmetic makes the check fail.

The datasheet counts used here are for a device with a 16-bit program counter (the ATmega328P): `call` and `ret` take 4 cycles, `rcall` 3, `jmp` 3, `rjmp` 2. Interrupt response (4 cycles) and the wake-up from sleep are not measured here.

## Run

From the repository root:

    make test-asm      # assemble both routines, then run them on simavr
    make tables        # regenerate ntc_table.inc and ntc_table.h after changing the NTC model

By hand, from this folder:

    avr-gcc -mmcu=atmega328p -nostdlib -I. -o ntc.elf ntc_test_stub.S ntc_lookup.S
    g++ -std=c++17 -Wall -Wextra -I. -o ntc_harness ntc_harness.cpp -lsimavr
    ./ntc_harness ntc.elf

    avr-gcc -mmcu=atmega328p -nostdlib -I. -o adc.elf adc_test_stub.S adc_oversample.S
    g++ -std=c++17 -Wall -Wextra -I. -o adc_harness adc_harness.cpp -lsimavr
    ./adc_harness adc.elf

    avr-gcc -mmcu=atmega328p -nostdlib -I. -o tick.elf timer_tick.S
    g++ -std=c++17 -Wall -Wextra -I. -o tick_harness tick_harness.cpp -lsimavr
    ./tick_harness tick.elf      # about 15 s: it simulates a few minutes of CPU time

    avr-gcc -mmcu=atmega328p -nostdlib -I. -o itime.elf instr_timing.S
    avr-gcc -mmcu=atmega328p -nostdlib -I. -o blink.elf blink.S
    g++ -std=c++17 -Wall -Wextra -o cycles_harness cycles_harness.cpp -lsimavr
    ./cycles_harness itime.elf blink.elf

The stub must be listed first so that it lands at address 0. The harness checks this and stops if it does not.

Install the tools with `sudo apt install gcc-avr binutils-avr avr-libc simavr libsimavr-dev`. `make doctor` checks that they are present.

## How the harnesses work

simavr's `BREAK` instruction does nothing without a debugger attached, so the harnesses stop on an address instead. Each test stub is a few `call` and spin-loop instructions at fixed flash addresses (the stub is linked first and each harness checks the layout). The harness sets the registers and the program counter, then steps the core until the program counter reaches the stop address. Results are read from `r25:r24`, and cycle counts include the CALL and RET.

## Limits to know about

- **simavr's ADC is not the model's ADC.** simavr takes the input as whole millivolts and converts with `mV * 1023 / vref`, truncated. This project's model rounds `v / 5 V * 1024` to the nearest code, and the ATmega328P datasheet formula uses 1024. So simavr cannot validate the ADC quantisation model. Step B does not use the ADC (the routine takes a code), so it is not affected. Step A injects codes by choosing the input millivolts that make simavr return the code wanted. The ADC timing is not affected: simavr samples the input about 2 ADC clocks after a start and completes the conversion after about 13, and the measured 1686 cycles per sample (with the loop code) agrees with the datasheet's 13 clocks.
- The analog dither path (PWM, filter, summing resistor, amplitude) exists only as the harness model described above.
- The `millis()` in `timer_tick.S` is a re-implementation of the Arduino core's algorithm, not the core's own code, and the pass-time distribution is assumed. The clock is taken as exactly 16 MHz, so a real board's oscillator error is not in these numbers. The Uno's ceramic resonator is typically only accurate to about 0.5 %.
- The beta-model NTC curve is itself a model. This work shows that the integer routine matches it, not that it matches a real thermistor.

## Related

- `../simulations/`: the C++ models this work validates (`analog_models.h`).
- `../unit/test_ntc_fixed.cpp`: unit tests for the reference and the generated table.
- Top-level `README.md`: the NTC calibration curve this routine implements.
