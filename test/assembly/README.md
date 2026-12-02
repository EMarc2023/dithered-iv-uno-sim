# AVR assembly on simavr

Assembly routines for the ATmega328P (the Uno's chip), run on the `simavr` simulator and checked against the C++ models of this project. The goal is to validate the models: if the integer routine that would run on the chip disagrees with the floating point model, one of them is wrong.

Nothing here is flashed to a real chip. The firmware in `../../src/` is unchanged and does not use these routines. Results come from a simulator, so cycle counts and timing are simulated, not measured on hardware.

## Status

| Step | Routine | State |
|---|---|---|
| B | NTC thermistor temperature from an ADC code (`ntc_lookup.S`) | done, verified for all 1024 codes |
| A | ADC oversampling (64 samples) with LFSR dither | planned |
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
| `ntc_harness.cpp` | The simavr harness: runs the routine for every ADC code and compares. |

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

## Run

From the repository root:

    make test-asm      # assemble, then run all 1024 codes on simavr
    make tables        # regenerate ntc_table.inc and ntc_table.h after changing the NTC model

By hand, from this folder:

    avr-gcc -mmcu=atmega328p -nostdlib -I. -o ntc.elf ntc_test_stub.S ntc_lookup.S
    g++ -std=c++17 -Wall -Wextra -I. -o ntc_harness ntc_harness.cpp -lsimavr
    ./ntc_harness ntc.elf

The stub must be listed first so that it lands at address 0. The harness checks this and stops if it does not.

Install the tools with `sudo apt install gcc-avr binutils-avr avr-libc simavr libsimavr-dev`. `make doctor` checks that they are present.

## How the harness works

simavr's `BREAK` instruction does nothing without a debugger attached, so the harness stops on an address instead. The stub is `call ntc_lookup` at address 0, then a one-instruction loop at byte address 4. For each code the harness puts the code in `r25:r24`, sets the program counter to 0 and steps the core until the program counter reaches 4. The result is then in `r25:r24`, and the cycle count includes the CALL and RET.

## Limits to know about

- **simavr's ADC is not the model's ADC.** simavr takes the input as whole millivolts and converts with `mV * 1023 / vref`, truncated. This project's model rounds `v / 5 V * 1024` to the nearest code, and the ATmega328P datasheet formula uses 1024. So simavr cannot validate the ADC quantization model. Step B does not use the ADC (the routine takes a code), so it is not affected. Step A will inject codes through the ADC by choosing the input millivolts that make simavr return the code wanted.
- The beta-model NTC curve is itself a model. This work shows that the integer routine matches it, not that it matches a real thermistor.

## Related

- `../simulations/`: the C++ models this work validates (`analog_models.h`).
- `../unit/test_ntc_fixed.cpp`: unit tests for the reference and the generated table.
- Top-level `README.md`: the NTC calibration curve this routine implements.
