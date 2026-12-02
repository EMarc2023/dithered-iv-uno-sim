# AVR assembly on simavr

Assembly routines for the ATmega328P (the Uno's chip), run on the `simavr` simulator and checked against the C++ models of this project. The goal is to validate the models: if the integer routine that would run on the chip disagrees with the floating point model, one of them is wrong.

Nothing here is flashed to a real chip. The firmware in `../../src/` is unchanged and does not use these routines. Results come from a simulator, so cycle counts and timing are simulated, not measured on hardware.

## Status

| Step | Routine | State |
|---|---|---|
| B | NTC thermistor temperature from an ADC code (`ntc_lookup.S`) | done, verified for all 1024 codes |
| A | ADC oversampling (64 samples) with LFSR dither (`adc_oversample.S`) | done, checked against the C++ reference and the README's dither results |
| C | Timer1 1 Hz tick (compare value 15624, prescaler 1024) | planned |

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

### How the analog side is modeled

The harness plays the analog circuit, because simavr has none. At the start of every ADC conversion it reads `OCR0A`, adds the dither offset to the sensor voltage, converts with the project's ADC model (`analog::adcCode`, round to nearest, 1024 steps), and feeds simavr the millivolt value that makes simavr return exactly that code. simavr's own ADC arithmetic is bypassed (see "Limits" below).

Not modeled: the PWM ripple, the RC filter settling time, `OCR0A` double buffering in fast PWM, ADC noise and nonlinearity. A real build would need the dither amplitude and filter set and checked on a bench.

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

The stub must be listed first so that it lands at address 0. The harness checks this and stops if it does not.

Install the tools with `sudo apt install gcc-avr binutils-avr avr-libc simavr libsimavr-dev`. `make doctor` checks that they are present.

## How the harnesses work

simavr's `BREAK` instruction does nothing without a debugger attached, so the harnesses stop on an address instead. Each test stub is a few `call` and spin-loop instructions at fixed flash addresses (the stub is linked first and each harness checks the layout). The harness sets the registers and the program counter, then steps the core until the program counter reaches the stop address. Results are read from `r25:r24`, and cycle counts include the CALL and RET.

## Limits to know about

- **simavr's ADC is not the model's ADC.** simavr takes the input as whole millivolts and converts with `mV * 1023 / vref`, truncated. This project's model rounds `v / 5 V * 1024` to the nearest code, and the ATmega328P datasheet formula uses 1024. So simavr cannot validate the ADC quantization model. Step B does not use the ADC (the routine takes a code), so it is not affected. Step A injects codes by choosing the input millivolts that make simavr return the code wanted. The ADC timing is not affected: simavr samples the input about 2 ADC clocks after a start and completes the conversion after about 13, and the measured 1686 cycles per sample (with the loop code) agrees with the datasheet's 13 clocks.
- The analog dither path (PWM, filter, summing resistor, amplitude) exists only as the harness model described above.
- The beta-model NTC curve is itself a model. This work shows that the integer routine matches it, not that it matches a real thermistor.

## Related

- `../simulations/`: the C++ models this work validates (`analog_models.h`).
- `../unit/test_ntc_fixed.cpp`: unit tests for the reference and the generated table.
- Top-level `README.md`: the NTC calibration curve this routine implements.
