---
inclusion: fileMatch
fileMatchPattern: ["src/**", "test/assembly/**", "platformio.ini"]
---

# Hardware constraints: Arduino Uno and ATmega328P

Loaded when working on the firmware, the assembly programs or the PlatformIO configuration. Sources are marked: **README** (this repository's `README.md`, which cites the datasheet figures it uses), **repo** (code or measured on the simulator), **library** (how a library is designed, not measured here).

## The chip
| Constraint | Value | Consequence for code |
|---|---|---|
| CPU | 8-bit AVR, no FPU, no hardware divide, hardware 8x8 multiplier (`mul`, 2 cycles) | `float` is software and slow. The assembly routines use integers only (README, repo) |
| Clock | 16 MHz, from a ceramic resonator typically accurate to about ±0.5 %, so 1 cycle = 62.5 ns and 1 ms = 16,000 cycles | Every time in the simulations assumes exactly 16 MHz. A real board's `millis()` can be off by seconds per hour (README) |
| Flash | 32 KB (16K words), the Uno bootloader takes the top 0.5 KB | Large tables cost flash. The NTC table is 62 entries, 124 bytes (repo) |
| SRAM | 2 KB at data addresses 0x0100-0x08FF. `RAMEND` = 0x08FF, the stack starts there | Keep buffers small, avoid dynamic allocation, wrap string literals in `F()` as `src/main.cpp` does (README, repo) |
| EEPROM | 1 KB, separate address space | not used by the project |
| Program counter | 14 bits (16K words). `call` and `ret` take 4 cycles, `rcall` 3, `jmp` 3, `rjmp` 2 | cycle counts in `README.md` and `test/assembly/README.md` assume this (repo, checked on simavr) |
| `unsigned long` | 32 bits, so `millis()` wraps after about 49.7 days | `millis() - lastRead` stays correct across the wrap because the subtraction is unsigned. The host mock uses 64 bits, so the wrap is not tested (repo) |
| `snprintf` | The AVR libc default has no `%f` | `src/main.cpp` formats floats with `dtostrf` (repo) |

## Pins (Uno name = ATmega328P port bit)
| Use | Pin | Notes |
|---|---|---|
| DS18B20 data | D2 = PD2 | needs the 4.7 kΩ pull-up to 5 V. The OneWire library drives the pin directly and disables interrupts during bit slots (library, not measured here), so a long interrupt routine can disturb a 1-Wire transfer |
| LCD I2C | A4 = PC4 (SDA), A5 = PC5 (SCL) | the pins are shared with ADC4 and ADC5, so A4 and A5 are not available as analog inputs while the TWI is used. A0-A3 stay free |
| Serial | D0 = PD0 (RXD), D1 = PD1 (TXD) | used by `Serial` at 9600 baud to the USB chip. Keep them free |
| On-board LED | D13 = PB5 | used by the `blink.S` example |
| NTC divider (optional, not fitted) | A0 = PC0 (ADC0) | divider 5 V - NTC - A0 - 10 kΩ - GND |
| Dither PWM (optional, not built) | D6 = PD6 (OC0A) | Timer0 PWM output |
| PWM outputs | D3, D5, D6, D9, D10, D11 | OC2B, OC0B, OC0A, OC1A, OC1B, OC2A |

## Timers and interrupts
- **Timer0 belongs to the Arduino core.** Its overflow interrupt keeps `millis()` and `delay()`. Do not reconfigure it in firmware. (The assembly dither example uses OC0A in a standalone program, which has no Arduino core.)
- Timer1 (16-bit) and Timer2 (8-bit) are free in this build. Timer1 in CTC mode with prescaler 1024 and `OCR1A` = 15624 gives exactly 1 s (16,000,000 cycles), checked on simavr.
- Writing a 16-bit timer register: high byte first, then low byte. Reading: low byte first, then high byte. ADC result: read `ADCL` first, then `ADCH`.
- Interrupt response is 4 cycles (datasheet, not measured separately here). A program that uses interrupts needs a vector table at address 0: 26 vectors of 4 bytes. Timer1 compare A is vector 11, at byte address 0x2C; Timer0 overflow is vector 16, at 0x40.
- `sbi` and `cbi` reach only I/O addresses 0x00-0x1F. `in` and `out` reach 0x00-0x3F. Data address = I/O address + 0x20. Registers above data address 0x5F need `lds` and `sts`.

## ADC
- 10 bits, 1024 codes. With a 5 V reference, 1 LSB = 4.883 mV.
- ADC clock = 16 MHz / prescaler. Prescaler 128 gives 125 kHz, and one conversion takes 13 ADC clocks = 1664 CPU cycles = 104 µs (measured on simavr: 1686 cycles per sample including loop code).
- The datasheet advises a source impedance of about 10 kΩ or less. The NTC divider's Thevenin resistance is the NTC in parallel with 10 kΩ, which is always below 10 kΩ.
- The reference is AVCC (the 5 V rail, which droops with load: about 4.95 V with the backlight on, from `sim_transient_supply`). An absolute-output sensor such as the TMP36 reads high when the rail droops. A ratiometric divider cancels it.
- The project's ADC model rounds to the nearest code (`analog::adcCode`). Whether the real converter's transitions follow that model has not been measured.

## DS18B20 and LCD
- 12-bit resolution = 0.0625 °C steps, conversion up to 750 ms, so the firmware starts a conversion and reads it a second later (`setWaitForConversion(false)`). Accuracy ±0.5 °C (README).
- The scratchpad power-on value is 85.0 °C and a missing sensor reads -127.0 °C. Both are treated as errors, so a true reading of exactly 85.0 °C is also reported as an error.
- Self-heating is about 0.7 °C for a bare TO-92 package in still air (simulated, assumed values).
- The LCD is 16 columns by 2 rows behind a PCF8574 backpack at I2C address 0x27 (0x3F on some boards). A line longer than 16 characters is cut. The longest reading line, `125.0 C  257.0 F`, is exactly 16.

## Power
Assumed (not measured): Uno board 45 mA, LCD logic 1.5 mA, backlight 20 mA, DS18B20 1 mA while converting, 4.7 kΩ pull-up. Total about 46.5 mA, or 66.5 mA with the backlight. USB source modelled as 5 V behind about 1 Ω.

## Rules that follow
1. Do not change the firmware's pins, I2C address or 12-bit resolution without updating `README.md`, the mocks and the tests.
2. Anything that needs more than a few hundred bytes of RAM needs a justification.
3. A cycle-count or timing claim must be backed by a harness run or labelled as a datasheet value.
4. The assembly programs in `test/assembly/` are for the simulator. Do not describe them as ready to flash.
