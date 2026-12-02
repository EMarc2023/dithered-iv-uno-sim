# Heat Sensor (Arduino Uno + DS18B20 + I2C LCD)

Reads room temperature once per second and shows it in °C and °F on a 16x2 I2C LCD and over serial (9600 baud).

The sensor in the build is a DS18B20, a digital temperature sensor with an internal 12-bit ADC. See "Two separate sensor paths" below for how it differs from the simulated NTC thermistor option.

The Uno's microcontroller is an ATmega328P, an 8-bit AVR chip. Its pins, memories, registers, clock and how to program it in assembly are in "The microcontroller: ATmega328P" below.

## Two separate sensor paths
This project has two temperature paths. They do not share hardware or firmware.

| | DS18B20 (the build) | NTC thermistor (simulation only) |
|---|---|---|
| Status | Wired and run by `src/main.cpp` | Modeled in `test/simulations/sim_analog.cpp`. Not built, no firmware |
| Sensor type | Digital temperature sensor | Analog resistor whose resistance depends on temperature |
| Where A/D conversion happens | Inside the DS18B20 (12-bit ADC) | In the Uno's 10-bit ADC on A0 |
| What the Uno receives | A digital temperature value over 1-Wire on D2 | A voltage from a divider on A0 |
| Uno ADC used | No | Yes |
| Conversion to °C | Done by the sensor (factory calibrated) | Done by the firmware (beta equation, needs calibration) |
| Extra parts | 4.7 kΩ pull-up | 10 kΩ fixed resistor |

Both end the same way: the Uno writes °C and °F to the LCD over I2C. The thermistor chain is described in "Optional analog path: NTC thermistor". Everything else in this README about wiring, the LCD and firmware refers to the DS18B20 build, except the analog, dither and coupled simulations, which model the Uno ADC.

## Why dithering matters for a temperature reading (modeled, NTC path only)

Everything in this section is modeled (`sim_dither_temperature`), not measured. It applies to the NTC thermistor path, which is a simulation and an assembly exercise. The DS18B20 firmware does not use the Uno ADC.

The chain, from the room to the number on the display:

```
temperature --> NTC resistance --> voltage at A0 --> ADC code (0..1023) --> temperature estimate
   T (°C)      R = 10k·exp(B(1/T-1/298.15))   5 V · 10k/(10k+R)        round(V / 4.883 mV)     inverse of the beta model
                                                                             |
                                       one code = a fixed step of voltage, but a step of 0.09 to 1 °C
```

The ADC only reports whole codes. Every voltage within one 4.883 mV step gives the same code, so every temperature within that step gives the same estimate. The size of that step in °C depends on the temperature, because the thermistor is non-linear (modeled, beta 3950):

| True temperature | One ADC code is | Worst-case error without dither (half a code) |
|---|---|---|
| 0 °C | 0.104 °C | ±0.052 °C |
| 25 °C | 0.088 °C | ±0.044 °C |
| 50 °C | 0.133 °C | ±0.066 °C |
| 85 °C | 0.359 °C | ±0.179 °C |
| 100 °C | 0.565 °C | ±0.282 °C |

Averaging 64 readings does not help on its own. A steady input gives the same code every time, so the average is that code. Adding ±1 LSB of triangular dither makes the code flip between neighbouring values in proportion to where the voltage sits inside the step. The 64-sample average then tracks the true voltage, and the estimate tracks the true temperature.

Worked example, true temperature 85.00 °C (modeled; the dithered value is one seeded run, seed 12345):

| Stage | Value |
|---|---|
| NTC resistance | 1086.7 Ω |
| Divider voltage at A0 | 4.5099 V |
| Exact position in ADC counts | 923.63 |
| ADC code without dither (rounded) | 924 |
| Estimate without dither | 85.132 °C (error +0.132 °C) |
| Estimate with dither, 64 samples | 85.020 °C (error +0.020 °C) |

The graphs plot the estimated temperature against the true temperature, with the ideal line (estimate equals truth). The first covers 25.0 to 25.5 °C, where one code is 0.09 °C. The second covers 84 to 86 °C, where one code is 0.36 °C and the steps are easy to see.

![Estimated vs true temperature from 25.0 to 25.5 C: the undithered estimate is a staircase, the dithered 64-sample estimate follows the ideal line](test/plots/dither_temperature_estimate.svg)

![Estimated vs true temperature from 84 to 86 C: the undithered estimate is a staircase, the dithered 64-sample estimate follows the ideal line](test/plots/dither_temperature_estimate_hot.svg)

*Modeled NTC (10 kΩ, beta 3950, 10 kΩ divider, 5 V reference, ideal 10-bit ADC). Red: one conversion, no dither. Green: average of 64 conversions with ±1 LSB triangular dither. Blue: the ideal line.*

Over the whole range the three lines would lie on top of each other at this scale, which is why the graphs zoom in. The error over one code step, across the temperature range:

![RMS temperature error without and with dither, and the size of one ADC code, from -10 to 120 C](test/plots/dither_temperature_resolution.svg)

| True temperature | One code | RMS error, no dither | RMS error, dither + 64 samples |
|---|---|---|---|
| 0 °C | 0.1044 °C | 0.0301 °C | 0.0067 °C |
| 50 °C | 0.1328 °C | 0.0385 °C | 0.0088 °C |
| 100 °C | 0.5648 °C | 0.1622 °C | 0.0338 °C |

The numbers above come from `test/plots/dither_temperature_range.csv` and are checked against it by `test/unit/test_docs.py`.

What this shows and what it does not:
- **Dither improves resolution, not accuracy.** It removes the quantization error of the ADC. It does not correct the thermistor tolerance, the beta value, the reference voltage or self-heating. A 1 % error in R25 shifts the estimate by about 0.2 °C near 25 °C (T²/B × 0.01), which is larger than the quantization error at 25 °C.
- **The benefit grows with temperature.** The thermistor curve is flat at the hot end, so one code spans a wider range of temperature. At 20 °C dither lowers the rms error from 0.025 °C to 0.005 °C. At 100 °C it lowers it from 0.16 °C to 0.03 °C.
- **Not on the chip yet.** The two assembly routines exist and are verified separately: `adc_oversample.S` returns the 64-sample sum, and `ntc_lookup.S` converts a whole ADC code. They are not chained, so the dithered reading is not converted to °C with its fractional part on the ATmega328P. This is outstanding (see `.kiro/specs/analog-sensing/tasks.md`).
- The analog dither network (PWM and RC filter) has not been built, and the ADC model has no noise or nonlinearity. Real ADC noise may already act as some dither.

## Simulation: Uno ADC with vs without dither (analog sensor path only)
These plots model the Uno's 10-bit ADC. The DS18B20 build does not use that ADC, so the plots do not describe its readings. They apply only to an analog sensor on A0, such as the NTC thermistor path. The dither is simulated, not built or measured.

**LSB** means least significant bit. For an ADC, 1 LSB is the smallest input change that moves the output code by one step: full-scale reference divided by the number of codes. For the Uno's 10-bit ADC with a 5 V reference, 1 LSB = 5 V / 1024 = 4.883 mV. Errors in these plots are given in LSB. As a temperature, 1 LSB is about 0.49 °C on a TMP36 or LM35 (10 mV/°C), and about 0.10-0.13 °C on the 10 kΩ NTC divider between 0 and 50 °C.

![ADC transfer characteristic, zoom: no dither gives a staircase, dithered 64-sample average follows the ideal line](test/plots/dither_transfer.svg)

*ADC input voltage vs output counts (modeled, N=64): the undithered ADC is a staircase, the dithered average follows the ideal line.*

![Averaged error in LSB vs input voltage, no dither and dither overlaid](test/plots/dither_compare.svg)

*Averaged error vs input voltage on one graph: up to 0.5 LSB without dither, about 0.2 LSB or less with dither.*

### Interpretation
- Without dither the ADC is a staircase. A steady input gives the same code on every sample, so averaging 64 samples returns the same staircase. The error is a sawtooth that reaches 0.5 LSB (2.44 mV) and has 0.289 LSB rms, however many samples are averaged.
- With dither, noise of a known size moves the input across code boundaries. The code then flips between neighbouring values in proportion to where the input sits between the steps, and the 64-sample average follows the true input. The error drops to 0.060 LSB rms and 0.21 LSB max (0.29 mV rms), about 4.8 times lower in rms.
- On a TMP36 that is 0.14 °C rms without dither and 0.03 °C rms with it. The remaining error is random noise from the dither itself. Per sample, the quantizer error (0.289 LSB rms) and the dither (0.408 LSB rms) add to 0.5 LSB rms, and averaging 64 samples divides that by √64 = 8, which gives 0.0625 LSB. This matches the simulated 0.060 to 0.062.
- Dither improves resolution and linearity (the staircase goes away). It does not improve accuracy. Gain, offset, reference error and the sensor's own tolerance are unchanged and are usually larger than 0.1 °C.

### Pros and cons of the dither settings used here (±1 LSB triangular, N = 64)
Pros:
- Removes the staircase and cuts the rms error by about 4.8 times in simulation.
- Needs no change to the sensor or divider. It is a signal added at the ADC input plus averaging in firmware.
- Triangular dither makes the error power independent of where the input sits between steps. A uniform ±0.5 LSB dither would not.
- ±1 LSB peak is small, so the signal stays well inside the ADC range away from the rails.

Cons:
- Costs 64 conversions per reading. At about 104 µs each that is about 6.7 ms of ADC time, which is fine at 1 reading per second but adds up on battery.
- Adds 0.408 LSB rms of noise to every individual sample. A single dithered sample is worse (0.5 LSB rms) than an undithered one (0.289 LSB rms). The benefit appears only after averaging.
- Residual error falls only as 1/√N. Halving it needs 4 times as many samples.
- Near 0 V and 5 V the ADC clamps at codes 0 and 1023, which biases the dithered average. The full-range statistics skip the outer 50 mV.
- Needs a dither source in hardware, which this project has not built (see "Dither details"). A PWM pin with an RC filter is not truly random and not exactly triangular.
- The simulation uses an ideal quantizer and does not model real Uno ADC noise, nonlinearity or reference drift. Real ADC noise may already act as some natural dither, so the undithered case may look better on hardware than modeled here.

Both plots are regenerated by the commands in "Commands: what to run to generate or regenerate what" (`sim_dither` in `test/simulations/`, then `python3 make_svg.py` in `test/plotting-tools/`).

## Parts
- Arduino Uno
- DS18B20 (TO-92 or waterproof probe)
- 4.7 kΩ resistor (pull-up)
- 16x2 LCD with I2C backpack (PCF8574, address 0x27 or 0x3F)

## Wiring
| DS18B20 | Uno |
|---|---|
| GND (pin 1) | GND |
| DATA (pin 2) | D2, plus 4.7 kΩ resistor from D2 to 5V |
| VDD (pin 3) | 5V |

| LCD backpack | Uno |
|---|---|
| GND | GND |
| VCC | 5V |
| SDA | A4 |
| SCL | A5 |

## Wiring diagram

DS18B20 (TO-92) pinout, viewed from the flat face with the pins pointing down. Left to right: GND, DATA, VDD.

```
     _____
    /     \
   | flat  |
   |  face |
    \_____/
     |  |  |
    GND DATA VDD
    (1) (2) (3)
```

Connections. D2, A4 and A5 are the Uno's names for pins PD2, PC4 and PC5 of the ATmega328P (see "The microcontroller: ATmega328P"):

```
   Arduino Uno (ATmega328P)                      DS18B20 (TO-92)
 +----------------------------+                 +-----------------+
 |                         5V |---+-------------| pin 3  VDD      |
 |                            |   |             |                 |
 | D2 = PD2 (port D, bit 2)   |---|--------+----| pin 2  DATA     |
 |                            |   |        |    |                 |
 |                        GND |---|--------|----| pin 1  GND      |
 |                            |   +-[4.7k]-+    +-----------------+
 |                            |   (pull-up from 5V to D2/DATA)
 |                            |
 |                            |
 | A4 = PC4 (SDA)             |--------------------- LCD SDA
 | A5 = PC5 (SCL)             |--------------------- LCD SCL
 |                         5V |--------------------- LCD VCC
 |                        GND |--------------------- LCD GND
 +----------------------------+
```

Circuit schematic, with the ATmega328P pins (DIP-28 pin numbers):

```
                                      5V o---+----------------------+-----------o LCD VCC
                                             |                      |
                                          [ 4.7k ]            DS18B20 pin 3 (VDD)
                                             |
        ATmega328P (DIP-28 pin numbers)      |
      +------------------------------+       |
 5V o-| 7 VCC,  20 AVCC              |       |
      |                              |       |
      |  4 PD2  (D2)                 |-------+----- DS18B20 pin 2 (DATA)
      |  27 PC4 (A4, SDA)            |------------------------------------o LCD SDA
      |  28 PC5 (A5, SCL)            |------------------------------------o LCD SCL
      |                              |
GND o-| 8 GND,  22 GND               |
      +------------------------------+

 GND o-----------------------------------+--------o LCD GND
                                          |
                                   DS18B20 pin 1 (GND)
```

LCD wiring at a glance:

```
 I2C backpack        Uno (ATmega328P)
 +---------+      +------------------+
 | GND     |------| GND              |
 | VCC     |------| 5V               |
 | SDA     |------| A4 = PC4 (SDA)   |
 | SCL     |------| A5 = PC5 (SCL)   |
 +---------+      +------------------+
```

Block diagram: power, analog and digital parts. `[A]` marks an analog part, `[D]` a digital part.

```
 MAINS 100-240 V AC (energy source; reaches the circuit only through the adapter)
   |
   v
 +--------------------------------+
 | [A] External adapter / charger |  isolated step-down + rectifier
 |     AC -> DC, inside adapter   |  (transformer or switch-mode)
 +--------------------------------+
   | 5 V DC (USB)  or  7-12 V DC (barrel jack)
   v
 +--------------------------------------------------------------+
 | Arduino Uno                                                  |
 |  [A] 5 V regulator (barrel jack only; USB is already 5 V)    |
 |        |                                                     |
 |        +==> 5 V rail ==========================+=========+   |
 |                                                |         |   |
 |  +-------------------------------------------+ |         |   |
 |  | ATmega328P: 8-bit AVR core, 16 MHz clock  | |         |   |
 |  |  [D]    CPU r0-r31 (8 bit), PC (14 bit)   | |         |   |
 |  |  [D]    Timer0: millis(); USART0: Serial  | |         |   |
 |  |  [A->D] 10-bit ADC (ADC0-5): unused here  | |         |   |
 |  |  [D]    no DAC (8-bit PWM only)           | |         |   |
 |  |  [D]    1-Wire on D2 = PD2 ---------------|-|--+      |   |
 |  |  [D]    I2C: A4 = PC4 SDA, A5 = PC5 SCL --|-|--|--+   |   |
 |  +-------------------------------------------+ |  |  |   |   |
 +------------------------------------------------|--|--|---|---+
                                                  |  |  |   |
        1-Wire (digital data) + 4.7k pull-up to 5V|  |  |   |
                          +-----[4.7k]------------+  |  |   |
                          |                         |  |   |
 +------------------------|-----------+             |  |   |
 | DS18B20                |           |             |  |   |
 |  [A] temperature sensing element   |             |  |   |
 |        |                           |             |  |   |
 |        v                           |             |  |   |
 |  [A->D] internal 12-bit ADC        |             |  |   |
 |        |                           |             |  |   |
 |  [D]   1-Wire output --------------+             |  |   |
 |  VDD pin 3 <-- 5 V rail, GND pin 1 <-- GND       |  |   |
 +--------------------------------------+           |  |   |
                                                    |  |   |
 +--------------------------------------------------|--|---|--+
 | LCD I2C backpack (PCF8574): [D] digital only     |  |   |  |
 |  SDA <-------------------------------------------+  |   |  |
 |  SCL <----------------------------------------------+   |  |
 |  VCC <-- 5 V rail, GND <-- GND                          |  |
 +---------------------------------------------------------+--+

 Optional analog sensor (not fitted, see test/simulations/sim_analog.cpp):
   TMP36 / LM35 / NTC divider -- [A] analog voltage - - -> A0 (10-bit ADC)
```

Reading the figure: the only analog-to-digital conversion in this build happens inside the DS18B20. Only digital signals (1-Wire, I2C) leave it. The Uno's ADC is idle, and nothing in the system is a DAC.

## The microcontroller: ATmega328P

The Arduino Uno's brain is an ATmega328P, an 8-bit AVR microcontroller. The firmware in `src/main.cpp` runs on it, and every pin, timer and serial port in this project belongs to it. This section covers what is on the chip, where the project's pins go, the register names and widths, the clock, and how to program the chip in assembly.

### Key facts

| | ATmega328P on the Uno |
|---|---|
| Core | 8-bit AVR RISC CPU. Harvard architecture (program and data are separate memories). 131 instructions, most take 1 clock cycle |
| Clock | 16 MHz on the Uno (the chip allows up to 20 MHz), so one clock cycle is 62.5 ns |
| Program memory | 32 KB flash, 16K words of 16 bits. The Uno's bootloader takes the top 0.5 KB |
| Data memory | 2 KB SRAM and 1 KB EEPROM |
| Registers | 32 general registers r0-r31 (8 bit each), 64 I/O registers and 160 extended I/O registers (8 bit each) |
| I/O pins | 23 in the 28-pin package: port B (8 pins), port C (7 pins), port D (8 pins) |
| Timers | Timer0 (8 bit), Timer1 (16 bit), Timer2 (8 bit), with six PWM outputs |
| ADC | 10 bit, 6 channels (A0-A5) in the 28-pin DIP. The 32-pin package of the SMD Uno has 8 |
| Serial | USART0, SPI, TWI (I2C) |

### Pins used in this build
The Arduino names (D2, A4, ...) are labels for pins of the ATmega328P. The pin numbers below are for the 28-pin DIP package.

```
                 ATmega328P, 28-pin DIP, top view
                        +----\/----+
    (RESET)       PC6  1|          |28  PC5  (ADC5, SCL)   A5 *
  * (RXD)  D0     PD0  2|          |27  PC4  (ADC4, SDA)   A4 *
  * (TXD)  D1     PD1  3|          |26  PC3  (ADC3)        A3
  * (INT0) D2     PD2  4|          |25  PC2  (ADC2)        A2
    (OC2B) D3     PD3  5|          |24  PC1  (ADC1)        A1
    (XCK)  D4     PD4  6|          |23  PC0  (ADC0)        A0
  *               VCC  7|          |22  GND  *
  *               GND  8|          |21  AREF
    (XTAL1)       PB6  9|          |20  AVCC *
    (XTAL2)       PB7 10|          |19  PB5  (SCK)         D13
    (OC0B) D5     PD5 11|          |18  PB4  (MISO)        D12
    (OC0A) D6     PD6 12|          |17  PB3  (MOSI, OC2A)  D11
           D7     PD7 13|          |16  PB2  (SS, OC1B)    D10
           D8     PB0 14|          |15  PB1  (OC1A)        D9
                        +----------+
 * = used in this build (Serial, 1-Wire, I2C, power)
```

| Uno pin | Port bit | DIP-28 pin | Used for |
|---|---|---|---|
| D0, D1 | PD0, PD1 | 2, 3 | USART0 RXD and TXD: `Serial` at 9600 baud, to the USB chip |
| D2 | PD2 | 4 | DS18B20 1-Wire data (the OneWire library drives the pin directly) |
| A4, A5 | PC4, PC5 | 27, 28 | TWI SDA and SCL to the LCD backpack |
| 5V, GND | VCC, AVCC, GND | 7, 20, 8, 22 | power |
| D13 | PB5 | 19 | on-board LED (the assembly example `blink.S` uses it) |
| A0 | PC0 | 23 | ADC0, the NTC divider of the optional analog path (not fitted) |
| D6 | PD6 | 12 | OC0A, Timer0 PWM output: the dither source of `adc_oversample.S` (not built) |

Timer0 also runs in this build: the Arduino core uses its overflow interrupt to keep `millis()`.

### Layout: CPU, memories and peripherals

```
 ATmega328P: 8-bit AVR core, Harvard architecture (separate program and data memory)

   PROGRAM MEMORY            CPU CORE                           DATA MEMORY
 +---------------------+     +------------------------------+     +--------------------------+
 | Flash  32 KB        |     | r0 ... r31   32 x 8 bit      |     | SRAM  2 KB               |
 | 16K words x 16 bit  |     |  X = r27:r26                 |     | 0x0100 - 0x08FF          |
 | byte addresses      |     |  Y = r29:r28   16 bit        |     | stack starts at RAMEND   |
 | 0x0000 - 0x7FFF     |     |  Z = r31:r30   each          |     | = 0x08FF, grows down     |
 |                     | --> |                              | <-> |                          |
 | Interrupt vectors:  |     | SREG   8 bit                 |     | Registers and I/O share  |
 | 26 x 4 bytes,       |     |  bits 7..0: I T H S V N Z C  |     | this address space:      |
 | 0x0000 - 0x0067     |     | SP    16 bit pair SPH:SPL    |     |  0x0000-0x001F r0-r31    |
 |                     |     |  (12 bits used)              |     |  0x0020-0x005F 64 I/O    |
 | PC  14 bit          |     |                              |     |  0x0060-0x00FF 160 more  |
 | (counts 16K words)  |     | ALU 8 bit; MUL 8x8 -> 16 bit |     | EEPROM 1 KB: separate    |
 |                     |     |                              |     | (0x000 - 0x3FF)          |
 |                     |     |                              |     |                          |
 +---------------------+     +------------------------------+     +--------------------------+
                                  |
 I/O bus: GPIO ports B C D, Timer0, Timer1, Timer2, ADC, TWI, USART0, SPI, watchdog, ...
```

Data address space and memories:

| Space | Range | Size | How it is reached |
|---|---|---|---|
| Flash (program) | 0x0000-0x7FFF (byte addresses) | 32 KB = 16K words | executed through the program counter; constants are read with `lpm` |
| General registers | data 0x0000-0x001F | 32 x 8 bit | r0-r31, named in instructions |
| I/O registers | data 0x0020-0x005F | 64 x 8 bit | `in` and `out` use the I/O address 0x00-0x3F (data address minus 0x20), `sbi` and `cbi` only reach I/O addresses 0x00-0x1F; `lds` and `sts` use the data address |
| Extended I/O registers | data 0x0060-0x00FF | 160 x 8 bit | `lds`, `sts` only |
| SRAM | data 0x0100-0x08FF | 2048 x 8 bit | `lds`, `sts`, `ld`, `st` through X, Y, Z, and `push`, `pop` for the stack |
| EEPROM | 0x000-0x3FF | 1024 x 8 bit | separate address space, through the EEAR, EEDR and EECR registers |

Peripherals and their sizes:

| Peripheral | Size and channels | Used in this build |
|---|---|---|
| GPIO ports B, C, D | three 8-bit ports (PORTx, DDRx, PINx), 23 pins | PD2 for the DS18B20 |
| Timer0 | 8-bit counter, 2 compare registers | `millis()` |
| Timer1 | 16-bit counter, 2 compare registers, 1 capture register | free (the assembly tick example uses it) |
| Timer2 | 8-bit counter, 2 compare registers | free |
| ADC | 10-bit result, 6 channels | not used (DS18B20 digitizes itself) |
| TWI (I2C) | 8-bit data register, bit rate register | LCD |
| USART0 | 8-bit data register, 12-bit baud rate register | `Serial` |
| SPI | 8-bit data register | free |

### Registers
Names follow `<avr/io.h>` from avr-libc (`avr-gcc -mmcu=atmega328p`). **Data address** is what `lds` and `sts` use. **I/O address** is what `in`, `out`, `sbi` and `cbi` use, and exists only for registers up to data address 0x5F (data address = I/O address + 0x20; `sbi` and `cbi` reach only I/O addresses up to 0x1F). The bit columns are listed from bit 7 down to bit 0, and `-` is an unused bit. A register of more than 8 bits is a low byte and a high byte at consecutive addresses. `make test-py` checks every address and bit position in these tables against the avr-gcc header.

The CPU also has registers that are not in the address space: the 14-bit program counter PC, and r0-r31 (8 bit each, with X = r27:r26, Y = r29:r28, Z = r31:r30 as 16-bit pointers).

**CPU and sleep**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `SREG` | 0x5F | 0x3F | 8 | I T H S V N Z C |  |
| `SPL` | 0x5D | 0x3D | 8 | all 8 bits | stack pointer, low byte (SP is the 16-bit pair SPH:SPL) |
| `SPH` | 0x5E | 0x3E | 8 | all 8 bits | stack pointer, high byte: RAMEND = 0x08FF needs 12 bits, so only its low 4 bits are used |
| `SMCR` | 0x53 | 0x33 | 8 | - - - - SM2 SM1 SM0 SE | sleep mode and sleep enable |

**GPIO (ports B, C, D; each register is 8 bits, bit n is pin Pxn)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `PORTB` | 0x25 | 0x05 | 8 | all 8 bits | output value, or pull-up when input |
| `DDRB` | 0x24 | 0x04 | 8 | all 8 bits | 1 = output |
| `PINB` | 0x23 | 0x03 | 8 | all 8 bits | read: pin level. write 1: toggles PORTB bit |
| `PORTC` | 0x28 | 0x08 | 8 | all 8 bits | 7 pins: PC0-PC5 are A0-A5, PC6 is RESET |
| `DDRC` | 0x27 | 0x07 | 8 | all 8 bits | 7 pins |
| `PINC` | 0x26 | 0x06 | 8 | all 8 bits | 7 pins |
| `PORTD` | 0x2B | 0x0B | 8 | all 8 bits | PD0 and PD1 are the serial lines |
| `DDRD` | 0x2A | 0x0A | 8 | all 8 bits |  |
| `PIND` | 0x29 | 0x09 | 8 | all 8 bits |  |

**Timer0 (8 bit counter)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `TCCR0A` | 0x44 | 0x24 | 8 | COM0A1 COM0A0 COM0B1 COM0B0 - - WGM01 WGM00 | output compare mode, waveform mode |
| `TCCR0B` | 0x45 | 0x25 | 8 | FOC0A FOC0B - - WGM02 CS02 CS01 CS00 | clock select (prescaler) |
| `TCNT0` | 0x46 | 0x26 | 8 | all 8 bits | the counter, 8 bit |
| `OCR0A` | 0x47 | 0x27 | 8 | all 8 bits | compare value A, 8 bit |
| `OCR0B` | 0x48 | 0x28 | 8 | all 8 bits | compare value B, 8 bit |
| `TIMSK0` | 0x6E | - | 8 | - - - - - OCIE0B OCIE0A TOIE0 | interrupt enables |
| `TIFR0` | 0x35 | 0x15 | 8 | - - - - - OCF0B OCF0A TOV0 | interrupt flags |

**Timer1 (16 bit counter; a 16-bit register is a low byte and a high byte, here at consecutive addresses)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `TCCR1A` | 0x80 | - | 8 | COM1A1 COM1A0 COM1B1 COM1B0 - - WGM11 WGM10 | output compare mode, waveform mode |
| `TCCR1B` | 0x81 | - | 8 | ICNC1 ICES1 - WGM13 WGM12 CS12 CS11 CS10 | waveform mode, clock select |
| `TCNT1` | 0x84-0x85 | - | 16 |  | the counter, 16 bit (TCNT1L, TCNT1H) |
| `ICR1` | 0x86-0x87 | - | 16 |  | input capture, 16 bit |
| `OCR1A` | 0x88-0x89 | - | 16 |  | compare value A, 16 bit (OCR1AL, OCR1AH) |
| `OCR1B` | 0x8A-0x8B | - | 16 |  | compare value B, 16 bit |
| `TIMSK1` | 0x6F | - | 8 | - - ICIE1 - - OCIE1B OCIE1A TOIE1 | interrupt enables |
| `TIFR1` | 0x36 | 0x16 | 8 | - - ICF1 - - OCF1B OCF1A TOV1 | interrupt flags |

**ADC (10 bit)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `ADMUX` | 0x7C | - | 8 | REFS1 REFS0 ADLAR - MUX3 MUX2 MUX1 MUX0 | reference, result alignment, channel |
| `ADCSRA` | 0x7A | - | 8 | ADEN ADSC ADATE ADIF ADIE ADPS2 ADPS1 ADPS0 | enable, start, flag, clock prescaler |
| `ADCSRB` | 0x7B | - | 8 | - ACME - - - ADTS2 ADTS1 ADTS0 | auto-trigger source |
| `ADC` | 0x78-0x79 | - | 16 |  | result, 10 bit: ADCL then ADCH (read ADCL first) |
| `DIDR0` | 0x7E | - | 8 | - - ADC5D ADC4D ADC3D ADC2D ADC1D ADC0D | digital input disable |

**TWI / I2C (what the LCD uses)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `TWBR` | 0xB8 | - | 8 | all 8 bits | bit rate, 8 bit |
| `TWSR` | 0xB9 | - | 8 | TWS7 TWS6 TWS5 TWS4 TWS3 - TWPS1 TWPS0 | status, prescaler |
| `TWDR` | 0xBB | - | 8 | all 8 bits | data, 8 bit |
| `TWCR` | 0xBC | - | 8 | TWINT TWEA TWSTA TWSTO TWWC TWEN - TWIE | control |

**USART0 (what Serial uses)**

| Register | Data address | I/O address | Width | Bits 7 to 0 | Purpose |
|---|---|---|---|---|---|
| `UCSR0A` | 0xC0 | - | 8 | RXC0 TXC0 UDRE0 FE0 DOR0 UPE0 U2X0 MPCM0 | status |
| `UCSR0B` | 0xC1 | - | 8 | RXCIE0 TXCIE0 UDRIE0 RXEN0 TXEN0 UCSZ02 RXB80 TXB80 | control |
| `UCSR0C` | 0xC2 | - | 8 | UMSEL01 UMSEL00 UPM01 UPM00 USBS0 UCSZ01 UCSZ00 UCPOL0 | frame format |
| `UBRR0` | 0xC4-0xC5 | - | 16 |  | baud rate, 12 bit (UBRR0L, UBRR0H bits 3..0) |
| `UDR0` | 0xC6 | - | 8 | all 8 bits | data, 8 bit |

Access rules worth knowing: for a 16-bit timer register write the high byte first, then the low byte; read the low byte first, then the high byte. For the ADC read `ADCL` first, then `ADCH`. On the chip, writing a 1 to a `PINx` bit toggles the matching `PORTx` bit.

### Clock and clock cycles
The Uno clocks the ATmega328P at 16 MHz from a ceramic resonator, so one clock cycle lasts 1 / 16 MHz = 62.5 ns and 1 ms is 16,000 cycles. A ceramic resonator is typically accurate to only about ±0.5 % (5000 ppm), against tens of ppm for a crystal, so the simulations here, which assume exactly 16 MHz, count ideal cycles and a real board's clock will be a little off. Every time in this project is counted in cycles of that clock.

- **The CPU:** the AVR fetches the next instruction while it executes the current one, so simple instructions finish in 1 cycle. Memory access, multiplies, branches that are taken, and calls take 2 to 4. The table below lists the instructions used in this project's assembly. The counts agree with the datasheet's instruction set summary, and `make test-asm` runs each instruction on the simulated chip and fails if simavr charges a different count.
- **Peripheral clocks are divided from the CPU clock:** a timer counts CPU cycles divided by its prescaler. Timer1 with prescaler 1024 and `OCR1A` = 15624 counts 1024 x 15625 = 16,000,000 cycles per period, which is exactly 1 s. The ADC clock is the CPU clock divided by 128, so 125 kHz, and one conversion takes 13 ADC clocks = 1664 CPU cycles = 104 µs.
- **Interrupts:** the datasheet gives 4 cycles to start an interrupt and 4 for `reti`. In the simulation, with the CPU busy in a loop, the time between two Timer1 interrupts varied by 2 cycles around 16,000,000 and did not drift.
- **Working example:** `test/assembly/blink.S` toggles PB5 with nothing but counted loops. Its toggle period is 128 x 62500 + 132 = 8,000,132 cycles = 500.008 ms, worked out by hand in the file and confirmed on the simulator.
- **Measured on the simulator in this project:** the NTC lookup takes 66 cycles (4.1 µs). A 64-sample ADC reading takes 107,928 cycles (6.75 ms), or 116,308 cycles (7.27 ms) with the LFSR dither.

| Cycles | Instructions |
|---|---|
| 1 | `nop`, `ldi`, `mov`, `movw`, `add`, `eor`, `inc`, `lsr`, `swap`, `cpi`, `in`, `out`, `cli`, `sei`; `brne` not taken; `sbrc` that does not skip |
| 2 | `adiw`, `sbiw`, `mul`, `lds`, `sts`, `ld Rd, X`, `st X, Rr`, `push`, `pop`, `sbi`, `cbi`, `rjmp`; `brne` taken; `sbrc` that skips a one-word instruction |
| 3 | `lpm Rd, Z`, `jmp`, `rcall`; `sbrc` that skips a two-word instruction |
| 4 | `call`, `ret`, `reti` |

### Programming it in assembly
The ATmega328P is programmed in AVR assembly with the GNU toolchain: `avr-gcc` assembles and links, `avr-objdump` disassembles, and `simavr` runs the result on a simulated chip. Install them with `sudo apt install gcc-avr binutils-avr avr-libc simavr libsimavr-dev` (`make doctor` checks them). Write the source in a file ending in capital `.S`, so that `avr-gcc` runs the C preprocessor first. That gives you `#include <avr/io.h>`, which defines the register names above.

A complete program, `test/assembly/blink.S` (22 bytes of flash), reduced to its working lines:

```
#define __SFR_OFFSET 0              /* register names become I/O addresses, as in/out/sbi need */
#include <avr/io.h>

        .section .text
start:                              ; flash address 0: the CPU starts here after reset
        sbi     DDRB, DDB5          ; PB5 (pin D13, the LED) is an output
loop:
        ldi     r16, 0x20           ; bit 5
        out     PINB, r16           ; writing 1 to a PINx bit toggles that pin
        ldi     r22, 32             ; outer counter
.Louter:
        ldi     r24, lo8(62500)     ; 16-bit inner counter in r25:r24
        ldi     r25, hi8(62500)
.Linner:
        sbiw    r24, 1              ; count down
        brne    .Linner
        dec     r22
        brne    .Louter
        rjmp    loop
```

What to run, and for what (from the repository root):

| Command | What it does |
|---|---|
| `avr-gcc -mmcu=atmega328p -nostdlib -Itest/assembly -o blink.elf test/assembly/blink.S` | Assemble and link for the ATmega328P. `-mmcu` selects the chip (register names, memory sizes, instruction set). `-nostdlib` leaves out the C startup code, so your program starts at address 0 and you write the interrupt vector table yourself if you use interrupts. `-I` is where `#include` looks for files |
| `avr-size blink.elf` | Flash and RAM used |
| `avr-objdump -d blink.elf` | Disassemble: shows the addresses and opcodes the assembler produced |
| `avr-nm -n blink.elf` | Symbols (labels and variables) in address order |
| `simavr -m atmega328p -f 16000000 blink.elf` | Run on the simulated chip at 16 MHz in real time, stop with Ctrl-C. Add `-g` to wait for a debugger (gdb) connection |
| `make test-asm` | Assemble every program in `test/assembly/`, run each on the simulator and check it against its C++ reference. See [test/assembly/README.md](test/assembly/README.md) |
| `avr-objcopy -O ihex -R .eeprom blink.elf blink.hex` | Make the Intel hex image that a programmer uploads |
| `avrdude -p m328p -c arduino -P /dev/ttyACM0 -b 115200 -U flash:w:blink.hex:i` | Upload to a real Uno through its bootloader (`sudo apt install avrdude`). **Not run in this project: there was no board.** The port name depends on your system |

Conventions used in this project's assembly:
- **Registers and arguments:** the `avr-gcc` calling convention, so a routine can be called from C. Arguments go in r25:r24 (then r23:r22, ...), the 16-bit result comes back in r25:r24, r18-r27, r30, r31 and r0 may be changed, r2-r17 and r28-r29 must be preserved, and r1 must be zero on return. A `mul` leaves a result in r1:r0, so clear r1 afterwards with `clr r1`.
- **Constants:** `lo8(x)` and `hi8(x)` give the low and high byte of a constant. `.equ` names a number. Labels that start with `.L` stay local to the file.
- **Memory:** `.section .text` is code in flash, `.section .bss` with `.skip n` reserves n bytes of SRAM starting at 0x0100, and a table in flash is read with `lpm`.
- **Interrupts:** a program that uses them needs a vector table of 26 four-byte `jmp` instructions at address 0, in a `.section .vectors`. The Timer1 compare A vector is number 11, at byte address 0x2C. `test/assembly/timer_tick.S` shows a full table.

Two warnings:
- The programs in `test/assembly/` are built to be run and checked on the simulator. They assume things the real build does not have (for example the analog dither network in `adc_oversample.S`), and their test stubs are not meant for a board.
- Uploading with `avrdude` replaces the sketch on the Uno. To get the temperature firmware back, run `pio run -t upload` again.

To read the assembly the compiler made for the Arduino firmware, build it with `pio run` and run `avr-objdump -d .pio/build/uno/firmware.elf` (not run in this project: PlatformIO is not installed here).

## ADC and DAC

| | Bits | Details |
|---|---|---|
| Uno ADC (ATmega328P) | 10 | Successive approximation, 6 channels (A0-A5), counts 0-1023. Default reference is 5 V (AVCC), so 1 LSB is about 4.88 mV. Optional 1.1 V internal reference gives about 1.07 mV per LSB, or use an external AREF. `analogRead()` takes about 104 µs at the default prescaler. |
| Uno DAC | none | The Uno has no true DAC. `analogWrite()` gives 8-bit PWM (0-255) on pins 3, 5, 6, 9, 10, 11. An RC low-pass filter turns it into an approximate analog voltage. |
| DS18B20 internal ADC | 9 to 12 (configurable) | Steps of 0.5, 0.25, 0.125, 0.0625 °C. Conversion takes up to 93.75, 187.5, 375, 750 ms. The firmware sets 12 bits (`SENSOR_RESOLUTION = 12` in `src/main.cpp`). |

- The current firmware does not use the Uno's ADC. The DS18B20 digitizes the temperature itself and sends it over 1-Wire.
- The Uno ADC matters only if you add an analog sensor (TMP36, LM35, NTC thermistor), modeled in `test/simulations/sim_analog.cpp`. For TMP36 and LM35 one count is about 0.49 °C.
- A4 and A5 carry I2C (SDA/SCL) here, so A0-A3 stay free for analog sensors.

### Where does the power come from? Is mains AC involved?
The ultimate energy source is mains AC (the wall outlet). The step-down and rectification happen before the Uno, inside an external isolated adapter. The ADC is not part of this chain.

    mains AC -> external adapter (isolation, step-down, rectifier, regulation) -> low-voltage DC -> Uno 5 V rail

- The adapter (transformer or switch-mode supply) outputs 5 V DC over USB, or 7-12 V DC on the barrel jack, where the Uno's onboard regulator makes 5 V. The supply simulations model the adapter output as a 5 V source with about 1 ohm series resistance (cable/polyfuse) and 10 uH.
- The circuit itself (Uno, DS18B20, LCD) runs entirely on low-voltage DC. It is never wired directly to mains. Mains reaches it only through the adapter.
- The ADC is not in the power path. An ADC converts sensor signal voltages, not supply power, so no step-down is needed "before the ADC" for this build.
- In this build the temperature is digitized inside the DS18B20 (internal 12-bit ADC) and sent over 1-Wire to D2. The Uno's 10-bit ADC is not used. The LCD backpack is digital only. There is no DAC.
- The Uno ADC is used only for the optional analog sensors (TMP36, LM35, NTC divider) in `test/simulations/sim_analog.cpp`.
- Measuring mains is a different use case, and there a step-down/isolation stage does sit before the ADC: a voltage transformer module (e.g. ZMPT101B) or a current transformer clamp, with a burden resistor, a DC bias to mid-rail (about 2.5 V), and an anti-alias filter.
- **Warning:** never connect mains directly to the Uno or this circuit. Mains work needs certified isolated modules and proper safety care.

## Optional analog path: NTC thermistor (modeled, not built)
This is not what the firmware does. It describes what an NTC thermistor build would do, using the model in `test/simulations/sim_analog.cpp`.

Signal chain:

    ambient temperature -> NTC resistance R(T) -> divider current I -> voltage at A0 -> Uno 10-bit ADC -> counts -> firmware converts to °C -> LCD

1. The air temperature changes the NTC's resistance (it falls as temperature rises). The thermistor's thermal mass adds lag.
2. The NTC sits in a divider, 5 V -- NTC -- A0 -- 10 kΩ -- GND. One current flows through both resistors: I = 5 V / (R_ntc + 10 kΩ).
3. The voltage at A0 is the drop across the fixed resistor: V = I × 10 kΩ = 5 V × 10k / (10k + R_ntc). It rises with temperature.
4. The ADC turns V into counts = round(V / 5 V × 1024), clamped to 0-1023. One count is 4.88 mV.
5. The firmware inverts the chain: V = counts × 5 / 1024, R_ntc = 10k × (5 − V) / V, then T = 1 / (1/298.15 + ln(R_ntc / 10k) / B) − 273.15, with B = 3950 and 10 kΩ at 25 °C (beta model).
6. The Uno writes the result to the LCD over I2C, as it does now. The LCD only sees digital data.

The microcontroller measures voltage, not current. The current is not sensed. It follows from the resistances and sets the voltage.

### NTC calibration curve (current and voltage to temperature)
Modeled values, 10 kΩ NTC (B = 3950), 10 kΩ fixed, 5 V, 10-bit ADC:

| T (°C) | R_ntc (Ω) | I (µA) | V at A0 (V) | ADC counts | Recovered T (°C) |
|---|---|---|---|---|---|
| -10 | 58246 | 73.3 | 0.733 | 150 | -10.01 |
| 0 | 33621 | 114.6 | 1.146 | 235 | 0.03 |
| 10 | 20175 | 165.7 | 1.657 | 339 | 9.97 |
| 20 | 12535 | 221.9 | 2.219 | 454 | 19.97 |
| 25 | 10000 | 250.0 | 2.500 | 512 | 25.00 |
| 30 | 8037 | 277.2 | 2.772 | 568 | 30.03 |
| 40 | 5302 | 326.8 | 3.268 | 669 | 39.98 |
| 50 | 3588 | 368.0 | 3.680 | 754 | 50.05 |

![NTC divider current vs temperature](test/plots/ntc_current.svg)

![NTC calibration curve: temperature vs voltage at A0](test/plots/ntc_calibration.svg)

- The curve is nonlinear. The slope is about 0.047 V/°C near 0 °C and about 0.037 V/°C near 50 °C in this divider, so one count is about 0.10 °C at 0 °C and 0.13 °C at 50 °C. The quantization error stays within about 0.06 °C from -10 to 50 °C.
- The curve comes from the beta model, not from measurements. A real part differs by its tolerance. For a real build, calibrate against a reference thermometer (for example the DS18B20) at two or more temperatures and fit R25 and B, or use the Steinhart-Hart equation with three points.
- Current is about 73-368 µA over this range, so the power in the NTC (I² × R) is about 0.3-0.6 mW, which heats a small bead measurably. The model ignores this here. The coupled model estimates it separately.
- Regenerate: `./sim_analog` (in `test/simulations/`) writes `test/plots/analog.csv` (columns `ntc_R_ohm`, `ntc_I_uA`, `ntc_V`, `ntc_cnt`, `ntc_T_rec_C`), then `python3 make_svg.py` (in `test/plotting-tools/`).

## Repository layout
```
src/                     Firmware: main.cpp (Arduino sketch) and temperature.h (hardware-independent logic)
platformio.ini           PlatformIO build configuration for the Uno
test/
  simulations/           Host simulations (C++) and the shared model headers they use
  plotting-tools/        Scripts that turn simulation CSVs into figures (make_svg.py, plots.gp)
  assembly/              AVR assembly for the ATmega328P, run on simavr and checked against the C++ models
  plots/                 CSV data written by the simulations and the figures built from it
  unit/                  Unit tests (C++ and Python), including the documentation link check
  mock/                  Arduino library stand-ins for host builds of the firmware
Makefile                 make test, lint, format-check, setup, doctor
pyproject.toml, uv.lock  Python dev tools and their pinned versions
.github/workflows/       CI
```

Each code folder has its own README: [test/simulations/README.md](test/simulations/README.md), [test/plotting-tools/README.md](test/plotting-tools/README.md) and [test/assembly/README.md](test/assembly/README.md).

## Prerequisites
Tested on Ubuntu. Running the firmware simulations and tests needs these system packages. `make doctor` checks them and prints the install command for anything missing.

| Needed for | Package or tool | Install on Ubuntu |
|---|---|---|
| Simulations and C++ tests | `g++` (C++17), `make` | `sudo apt install g++ make` |
| Python scripts and tests | `python3` (3.10 or newer) | `sudo apt install python3` |
| Lint (C++) | `cppcheck` | `sudo apt install cppcheck` |
| AVR assembly tests | `avr-gcc`, `binutils-avr`, `avr-libc`, `simavr`, `libsimavr-dev` | `sudo apt install gcc-avr binutils-avr avr-libc simavr libsimavr-dev` |
| Python environment | `uv` | `curl -LsSf https://astral.sh/uv/install.sh \| sh` (or `pipx install uv`) |
| Lint and format | `ruff`, `clang-format`, `clang-tidy` | Installed into `.venv` by `make setup`. Versions are pinned in `uv.lock`. |
| Uploading to the board | PlatformIO (`pio`) | See "Build and upload". Not needed for the simulations or tests. |
| Uploading assembly to a real Uno (optional) | `avrdude` | `sudo apt install avrdude`. See "Programming it in assembly". Not needed for the tests |
| Optional plots | `gnuplot` | `sudo apt install gnuplot`. Only for `test/plotting-tools/plots.gp`. |

One-time setup from the repository root:

    sudo apt install g++ make python3 cppcheck gcc-avr binutils-avr avr-libc simavr libsimavr-dev
    make setup
    make doctor

## Tests and lint
Run from the repository root.

| Command | What it does |
|---|---|
| `make doctor` | Checks that every required tool is installed. |
| `make setup` | Runs `uv sync --locked`: creates `.venv` with the exact tool versions in `uv.lock`. Needs network access once. |
| `make test` | Runs everything below. |
| `make test-cpp` | Builds and runs every C++ unit test in `test/unit/` (firmware logic, firmware against mocks, and the shared simulation models). |
| `make test-sims` | Reruns every `test/simulations/sim_*.cpp` simulation in a scratch folder and fails if any CSV it writes differs from the committed one in `test/plots/`. About 5 s. |
| `make test-tables` | Fails if the generated NTC table files in `test/assembly/` differ from what the generator writes now. `make tables` regenerates them. |
| `make test-asm` | Assembles the AVR routines in `test/assembly/` and runs them on a simulated ATmega328P (simavr): the NTC lookup for every ADC code, the 64-sample dithered ADC reading on a 401-point sweep, and the Timer1 tick against `millis()` polling (about 15 s), plus the clock cycles of each instruction and the `blink.S` example. The first two must match their C++ references exactly, and all three must agree with the results in this README. |
| `make test-py` | Runs the Python tests: `test_make_svg.py` (plot generator and committed figures) and `test_docs.py` (every link and file name in the READMEs, and the register tables against the avr-gcc header). |
| `make lint` | Runs clang-tidy and cppcheck on `src/`, `test/simulations/`, `test/assembly/` and `test/unit/`, and ruff on `test/`. |
| `make format-check` | Fails if any C++ or Python file needs reformatting. `make format` fixes them. |

To change a dev tool version, edit the `dev` group in `pyproject.toml`, run `uv lock`, and commit `uv.lock`.

- `src/temperature.h` holds the hardware-independent firmware logic (sensor error check, °C to °F, LCD line formatting). `src/main.cpp` calls it. The firmware tests run `main.cpp` unmodified against the mocks in `test/mock/`, with a fake clock.
- The formulas the simulations share live in headers in `test/simulations/`, so each is defined once and unit tested:

| Header | Contents | Used by |
|---|---|---|
| `analog_models.h` | Uno ADC, NTC divider, TMP36/LM35, DS18B20 quantization, triangular dither | `sim_analog`, `sim_dither`, `sim_dither_temperature`, `sim_thermal`, `sim_coupled` |
| `supply_model.h` | Assumed board currents, source and pull-up values, total rail current | `sim_supply`, `sim_battery`, `sim_coupled`, `sim_transient_supply` |
| `models.h` | Series RLC supply rail and thermal RC chain (RK4) | `sim_transient_supply`, `sim_thermal`, `sim_coupled` |
| `timer_model.h` | AVR timer compare-value search | `sim_timer` |
| `battery_model.h` | Duty-cycle average current and battery life | `sim_battery` |
| `sampling_model.h` | Polling vs Timer1-flag sampling on a fake clock | `sim_sampling` |

- `test/assembly/` holds AVR assembly programs that run on simavr and are checked against the C++ models: an integer NTC lookup (exact match with its C++ reference for all 1024 ADC codes, within 0.07 °C of the floating point model between -10 and 50 °C), a 64-sample ADC reading with LFSR dither, and a Timer1 1 Hz tick compared with `millis()` polling. See [test/assembly/README.md](test/assembly/README.md).
- The Python tests also check that every SVG regenerates identically from the committed CSVs and that every image linked in this README exists.
- Changing a model or an assumption changes the simulation output, and `make test-sims` then fails until the CSVs in `test/plots/` are regenerated and committed on purpose (see the commands below, then `make_svg.py`).
- The `main()` of each `sim_*.cpp` (printing and CSV writing) is checked by the CSV comparison only, not by unit tests.
- GitHub Actions (`.github/workflows/ci.yml`) runs `make test`, `make lint` and `make format-check` on every push to `main` and on pull requests.

## Commands: what to run to generate or regenerate what
The code is split into two folders, and `test/plots/` holds the data and figures that connect them:

| Folder | Role | Run commands from |
|---|---|---|
| `test/simulations/` | Simulation programs (C++). Write CSV data to `test/plots/`. See `test/simulations/README.md`. | `test/simulations/` |
| `test/plotting-tools/` | Plot generators. Read the CSVs and write SVG (or PNG) figures to `test/plots/`. See `test/plotting-tools/README.md`. | `test/plotting-tools/` for `plots.gp`; `make_svg.py` works from any folder |

Run every `g++` and `./sim_*` command from `test/simulations/`, not the project root. The simulations write to `test/plots/` and include `src/main.cpp` through relative paths, so running them from another folder fails.

    cd test/simulations   # from the repository root

Simulations (run in `test/simulations/`):

| Command | Generates | Notes |
|---|---|---|
| `g++ -std=c++17 -Wall -I../mock -o sim sim.cpp && ./sim` | Table printed in the terminal (runs `src/main.cpp` against the mocks in `test/mock/`) | No files written. `-I../mock` is required. It may print a `-Wformat-truncation` warning from `src/main.cpp`; the build still succeeds. |
| `g++ -std=c++17 -Wall -o sim_analog sim_analog.cpp && ./sim_analog` | `test/plots/analog.csv` (0.5 C steps) | Also prints the terminal table (10 C steps). |
| `g++ -std=c++17 -Wall -o sim_supply sim_supply.cpp && ./sim_supply` | `test/plots/supply.csv` | |
| `g++ -std=c++17 -Wall -o sim_dither sim_dither.cpp && ./sim_dither` | `test/plots/dither.csv` | ADC transfer with and without dither. |
| `g++ -std=c++17 -Wall -o sim_dither_temperature sim_dither_temperature.cpp && ./sim_dither_temperature` | `test/plots/dither_temperature.csv`, `dither_temperature_hot.csv`, `dither_temperature_range.csv` | NTC temperature estimate with and without dither, in °C. |
| `g++ -std=c++17 -Wall -o sim_transient_supply sim_transient_supply.cpp && ./sim_transient_supply` | `test/plots/inrush.csv`, `test/plots/loadstep.csv`, `test/plots/loadstep_summary.csv` | Power-up ringing and load step vs capacitor. Needs the shared headers in this folder. |
| `g++ -std=c++17 -Wall -o sim_thermal sim_thermal.cpp && ./sim_thermal` | `test/plots/thermal.csv` | Bare TO-92 vs probe, step and self-heating. Needs the shared headers in this folder. |
| `g++ -O2 -std=c++17 -Wall -o sim_coupled sim_coupled.cpp && ./sim_coupled` | `test/plots/coupled.csv` | Rail droop + self-heating + ADC. About 4 s with `-O2` (much slower without). Needs the shared headers in this folder. |
| `g++ -std=c++17 -Wall -o sim_timer sim_timer.cpp && ./sim_timer` | `test/plots/timer.csv`, `test/plots/timer_sweep.csv` | Timer1/Timer2 compare-value arithmetic. Pure arithmetic, no `main.cpp`, no mocks. |
| `g++ -std=c++17 -Wall -o sim_sampling sim_sampling.cpp && ./sim_sampling` | `test/plots/sampling.csv`, `test/plots/sampling_hist.csv` | Polling vs Timer1-flag sampling with a fake clock and seeded loop() pass times. No `main.cpp`, no mocks. |
| `g++ -std=c++17 -Wall -o sim_battery sim_battery.cpp && ./sim_battery` | `test/plots/battery.csv` | Duty-cycle battery life estimate (assumed currents, 2000 mAh). Pure arithmetic, no `main.cpp`, no mocks. |

Plotting (run in `test/plotting-tools/`):

| Command | Generates | Notes |
|---|---|---|
| `python3 make_svg.py` | `test/plots/analog_voltage.svg`, `analog_counts.svg`, `analog_error.svg`, `ntc_current.svg`, `ntc_calibration.svg`, `supply_current.svg`, `supply_power.svg`, `dither_transfer.svg`, `dither_error.svg`, `dither_compare.svg`, `dither_temperature_estimate.svg`, `dither_temperature_estimate_hot.svg`, `dither_temperature_resolution.svg`, `inrush_voltage.svg`, `inrush_current.svg`, `loadstep_dip.svg`, `loadstep_peak.svg`, `loadstep_settle.svg`, `thermal_step.svg`, `thermal_lag.svg`, `thermal_selfheat.svg`, `coupled_rail.svg`, `coupled_tmp36_stack.svg`, `coupled_total.svg`, `timer_error.svg`, `timer_reach.svg`, `sampling_interval.svg`, `sampling_drift.svg`, `sampling_hist.svg`, `battery_life.svg`, `battery_life_log.svg` | Standard library only. Only reads the CSVs, so the CSVs must already exist. |
| `gnuplot plots.gp` | PNG versions of the analog and supply plots in `test/plots/` | Optional. Needs gnuplot (`sudo dnf install gnuplot` or `yum install gnuplot` on Amazon Linux/RHEL). Not run yet. Does not cover the dither, transient, thermal or coupled plots. |

Firmware (run from the project root):

| Command | Does | Notes |
|---|---|---|
| `pio run -t upload`, `pio device monitor` | Firmware upload and serial monitor | Run from the project root. See "Build and upload". |

Regenerate everything (SVGs):

    cd test/simulations
    g++ -std=c++17 -Wall -o sim_analog sim_analog.cpp && ./sim_analog
    g++ -std=c++17 -Wall -o sim_supply sim_supply.cpp && ./sim_supply
    g++ -std=c++17 -Wall -o sim_dither sim_dither.cpp && ./sim_dither
    g++ -std=c++17 -Wall -o sim_transient_supply sim_transient_supply.cpp && ./sim_transient_supply
    g++ -std=c++17 -Wall -o sim_thermal sim_thermal.cpp && ./sim_thermal
    g++ -O2 -std=c++17 -Wall -o sim_coupled sim_coupled.cpp && ./sim_coupled
    g++ -std=c++17 -Wall -o sim_timer sim_timer.cpp && ./sim_timer
    g++ -std=c++17 -Wall -o sim_sampling sim_sampling.cpp && ./sim_sampling
    g++ -std=c++17 -Wall -o sim_battery sim_battery.cpp && ./sim_battery
    cd ../plotting-tools
    python3 make_svg.py

What to rerun after a change:

| You changed | Rerun |
|---|---|
| `sim_analog.cpp` | `sim_analog`, then `make_svg.py` |
| `sim_supply.cpp` | `sim_supply`, then `make_svg.py` |
| `sim_dither.cpp` | `sim_dither`, then `make_svg.py` |
| `sim_dither_temperature.cpp` | `sim_dither_temperature`, then `make_svg.py` |
| `sim_transient_supply.cpp` | `sim_transient_supply`, then `make_svg.py` |
| `sim_thermal.cpp` | `sim_thermal`, then `make_svg.py` |
| `sim_coupled.cpp` | `sim_coupled`, then `make_svg.py` |
| `sim_timer.cpp` | `sim_timer`, then `make_svg.py` |
| `sim_sampling.cpp` | `sim_sampling`, then `make_svg.py` |
| `sim_battery.cpp` | `sim_battery`, then `make_svg.py` |
| `models.h` (shared RLC and thermal models, package values) | all three of `sim_transient_supply`, `sim_thermal`, `sim_coupled`, then `make_svg.py` |
| `analog_models.h` | `sim_analog`, `sim_dither`, `sim_dither_temperature`, `sim_thermal`, `sim_coupled`, then `make_svg.py` |
| `supply_model.h` | `sim_supply`, `sim_battery`, `sim_coupled`, `sim_transient_supply`, then `make_svg.py` |
| `timer_model.h`, `battery_model.h` or `sampling_model.h` | `sim_timer`, `sim_battery` or `sim_sampling` respectively, then `make_svg.py` |
| `make_svg.py` (plot styling, titles, colors) | `make_svg.py` only |
| `plots.gp` | `gnuplot plots.gp` only |
| `src/main.cpp` or `test/mock/*` | `sim` (the three plot sims do not use `main.cpp`, so the CSVs and SVGs stay the same) |

## Plots
The simulations also write CSV data to `test/plots/`, and the plots are built from it. All values are modeled, not measured. Commands are in the section above.

- Open the `.svg` files in a browser. Plots: `analog_voltage`, `analog_counts`, `analog_error` (TMP36, LM35, NTC), `supply_current`, `supply_power`, `dither_transfer`, `dither_error`, `dither_compare` (no dither vs dither on one graph: averaged error in LSB against input voltage), plus the transient, thermal and coupled plots listed in the command table (described under "Transient, thermal and coupled models"), and the timer and sampling plots (`timer_error`, `timer_reach`, `sampling_interval`, `sampling_drift`, `sampling_hist`, described under "Timer arithmetic and polling vs interrupt"), and the battery plots (`battery_life`, `battery_life_log`, described under "Battery life with sleep (estimate)").
- Dither sim: "IV characteristic" is read as the ADC input-voltage to output-code transfer characteristic. It compares (a) single sample, (b) 64-sample average without dither (identical staircase), (c) 64-sample average with triangular dither of +-1 LSB (seeded PRNG). Only the dither is modeled (the ADC is an ideal quantizer with no noise); real Uno ADC noise and a real dither source (e.g. a PWM pin with an RC filter) were not measured.
- `test/plotting-tools/plots.gp` draws the same plots as PNG. It was written without gnuplot available, so it has not been run. The SVG files were checked to be well-formed XML.
- The terminal tables are unchanged (analog table still uses 10 C steps).

### Transient, thermal and coupled models
All three are C++ with fixed-step RK4 (shared code in `test/simulations/models.h`). Every parameter is an assumption, printed at the top of each run. They are estimates, not measurements.

**Rail transients (`sim_transient_supply`)**
- Model: source 5 V, series R = 1 ohm (as `sim_supply`), series L = 10 uH, board capacitor C with ESR. States are inductor current and capacitor voltage: `L diL/dt = Vs - R iL - v`, `C dvc/dt = iL - iload`, `v = vc + ESR (iL - iload)`. Loads: Uno + LCD logic 46.5 mA (starts at 3.5 V), backlight +20 mA, DS18B20 conversion +1 mA, 4.7k pull-up to the rail while the bus is low.
- Power-up (C = 10 uF, ESR 20 mohm): zeta = 0.51, ring period 73 us, 15.5 % overshoot (5.78 V peak). The simulated no-load run matches the analytic values (period 73.04 us, overshoot 15.53 %, second peak 5.0187 V). Steady states match `sim_supply` (4.9535 V, 4.9335 V). Plots: `inrush_voltage`, `inrush_current`.
- Load step (+20 mA at 50 us, 100 nF / 10 uF / 100 uF with ESR 0.3 ohm): a small capacitor rings (100 nF dips 204 mV for 20 mA, about `dI sqrt(L/C)`), 10 uF dips 25.7 mV, 100 uF only reaches the 20 mV DC drop (`R dI`) but needs about 330 us to settle. A 1 mA conversion start scales down 20 times (linear model). Plots: `loadstep_dip`, `loadstep_peak`, `loadstep_settle`.
- Limits: loads are ideal constant currents, the Uno's own capacitors and regulator are folded into one C, the cable L and R are guesses, and a real USB host limits inrush differently.

**Thermal (`sim_thermal`)**
- Model: lumped chain die -> body -> (sheath) -> still air, `C_i dT_i/dt = (T_{i-1}-T_i)/R_{i-1} + (T_{i+1}-T_i)/R_i + P_i`. Bare TO-92: 0.005 and 0.1 J/K, 20 and 180 K/W (200 K/W, tau about 19 s). Probe: adds a 0.7 J/K stainless sheath, 30 and 106 K/W (156 K/W, tau about 89 s). Self-heating: 5 mW (1 mA x 5 V) for 0.75 s of each second, so 3.75 mW mean. The reading is taken at the end of each conversion and rounded to 0.0625 C.
- Results: single-RC integrator check reaches 63.2 % at 18.00 s (tau = 18 s). Without self-heating the bare sensor reaches 63.2 % of a 10 C step at 19.0 s and the probe at 88.6 s, equal to the Elmore estimates. Self-heating raises the die 0.75 C (bare, analytic 0.75) and 0.58 C (probe, analytic 0.585). Plots: `thermal_step`, `thermal_lag`, `thermal_selfheat`.
- Limits: still air only (no airflow or liquid), heat capacities and resistances are rough, and the die-to-body path is lumped.

**Coupled (`sim_coupled`)**
- Model: the RLC rail runs continuously (4 us step) with the load changes above (backlight on at 100 s, 1 Hz conversion cycle). The rail value at each reading feeds an ADC whose reference is the rail while the firmware assumes 5.00 V. Three sensors share the rail, each with the bare TO-92 thermal chain and its own self-heating: DS18B20 (digital), TMP36 (0.5 V + 10 mV/C, absolute output, so a lower reference raises the reading), and an NTC divider (10k, B = 3950, rail -- NTC -- A0 -- 10k -- GND, ratiometric so the reference cancels). Room air steps 25 -> 27 C at 200 s. ADC readings use N = 64 averaging with +-1 LSB TPDF dither.
- Error stack (reading minus true air) = thermal lag + self-heating + reference droop + ADC. The terms add exactly because each is defined as a difference of successive pipeline stages.
- Results: the backlight lowers the rail from 4.9532 to 4.9332 V, which moves the TMP36 reference error from +0.71 to +1.02 C. The NTC shows no reference error. Self-heating is about 0.69 C (DS18B20), 0.05 C (TMP36), 0.12 C (NTC). The ADC term stays below 0.08 C. Lowest rail after start-up is 4.9262 V (backlight turn-on ring). Plots: `coupled_rail`, `coupled_tmp36_stack`, `coupled_total`.
- Limits: the three sensors share one thermal chain model for simplicity, the ADC sees the rail at a quiet moment, and real NTC beads self-heat differently from this chain. The microsecond inrush is in `sim_transient_supply`, not repeated at the 300 s scale.

### Timer arithmetic and polling vs interrupt
Two host-side models. Both are models, not measurements. They do not prove register-level behaviour on a real Uno. The firmware (`src/main.cpp`) is not changed by them and still polls `millis()`. `sim_timer` and `sim_sampling` use only host g++ (C++17). The register-level behaviour is checked separately by an AVR assembly program run on a simulated ATmega328P (see "Assembly check" under each model below).

**Timer compare arithmetic (`sim_timer`)**
- Model: CTC mode, period = prescaler x (OCR + 1) / 16 MHz. For each target it tries every Timer1 prescaler (1, 8, 64, 256, 1024) and every OCR1A from 0 to 65535 (count 1 to 65536), and keeps the smallest error. When several settings are equally exact it keeps the largest prescaler. The 8-bit Timer2 (prescalers 1, 8, 32, 64, 128, 256, 1024, count 1 to 256) is searched the same way for comparison. Timer0 is not searched: it drives `millis()` and `delay()` and must not be changed.
- Limits of the hardware: Timer1 reaches 0.0625 us to 4.194 s, Timer2 only up to 16.384 ms.
- Checks against the formulas (the program exits non-zero if they fail): 1 s is exact with prescaler 1024 and OCR1A = 15624 (16 MHz / 1024 = 15,625 Hz). 1 kHz is exact with prescaler 64 and OCR1A = 249 (250,000 Hz / 250). 333.3 ms needs 20831.25 counts at prescaler 256, so the best OCR1A is 20830 and the error is -12.0 ppm. 12.345 ms is exact on Timer1 (prescaler 8, OCR1A 24689) but 567 ppm off on Timer2. 5 s cannot be reached: the best is 4194.304 ms.
- Plots: `timer_error` (Timer1 error per target on a log10(1 + ppm) axis, so 0 means exact), `timer_reach` (best achievable period against target, both timers, log-log; Timer2 flattens at 16.384 ms).
- Assembly check: `test/assembly/timer_tick.S` sets Timer1 up the way this model says (CTC, prescaler 1024, OCR1A = 15624) and runs on a simulated ATmega328P in simavr. With the CPU asleep, 20 consecutive Timer1 interrupts were exactly 16,000,000 CPU cycles apart. With a busy main loop the intervals varied by at most 2 cycles (15,999,999 to 16,000,001) and the worst drift from an ideal 1 s clock was 1 cycle. See [test/assembly/README.md](test/assembly/README.md).
- Limits: a 16 MHz that is exactly 16 MHz (a ceramic resonator like the Uno's is typically only accurate to about 0.5 % (5000 ppm), which shifts every period by the same amount), no interrupt entry latency in the model itself (the assembly check measures it: about 2 cycles of jitter), no register-level behaviour in the model itself.

**Polling vs interrupt (`sim_sampling`)**
- Model: a fake clock and 1000 readings per method. The loop() pass time is an assumption, not a measurement: each pass takes a random time, uniform from 0.5 to 10 ms (stand-in for I2C LCD writes and printing), drawn from `std::mt19937` with seed 12345. The range is the constants `PASS_MIN_MS` and `PASS_MAX_MS` at the top of `test/simulations/sim_sampling.cpp`. Every pass costs this time, including passes that read nothing, which is a simple and somewhat pessimistic choice.
- Polling copies the check in `src/main.cpp`: `lastRead` is set to `millis()` (whole ms) at the time of the check, so the interval is 1000 ms plus the wait until the next loop() pass starts. Interrupt: Timer1 CTC with prescaler 1024 and OCR1A = 15624 (exact 1.000 s) sets a flag at k x 1000 ms, and loop() reads at the start of its next pass. The latency does not move the next tick.
- Result (seed 12345, 1000 readings): polling mean interval 1002.984 ms, sd 2.425 ms, min 999.153, max 1009.160, cumulative drift 2981.3 ms after 999 intervals, growing steadily. Interrupt mean 999.998 ms, sd 3.281 ms, min 991.752, max 1009.150, drift -2.0 ms (bounded by the latency, not accumulating).
- Expected value check: the mean excess is not the mean pass time (5.25 ms). A tick or check lands inside a pass with probability proportional to its length, so the mean wait is E[d^2] / (2 E[d]) = 3.341 ms for the 0.5 to 10 ms range, minus about 0.5 ms because `millis()` truncates `lastRead`. That predicts a mean of about 1002.84 ms, and the run gives 1002.98 ms (0.14 ms higher, about two standard errors of the mean). The interrupt mean latency is 3.27 ms against 3.34 ms expected.
- The interrupt intervals have a larger spread (sd 3.3 ms against 2.4 ms) because each reading's latency is independent and the interval is the difference of two latencies. The gain is the absence of drift, not smaller jitter.
- Plots: `sampling_interval` (interval against sample index, both methods), `sampling_hist` (0.5 ms bins), `sampling_drift` (cumulative drift against sample index).
- Assembly check: `test/assembly/timer_tick.S` runs both methods on a simulated ATmega328P with a busy loop whose pass time is random, 0.5 to 9.9 ms (an LFSR with a fixed seed). Polling uses a `millis()` kept the way the Arduino core does it (Timer0 overflow every 1.024 ms plus a fractional correction). Over 60 intervals, polling gave a mean interval of 1002.89 ms and sd 2.43 ms, and fell behind by 173.4 ms (predicted 169.2 ms from the formula above). The C++ model run with the same pass times gave 1002.69 ms and sd 2.50 ms. The interrupt method gave a mean of 999.98 ms and sd 3.18 ms, with drift within 7.6 ms, less than one pass. The mean wait from interrupt to reading was 3.44 ms (formula: 3.32 ms). So the model's assumption that `millis()` behaves like a whole-millisecond clock holds in this simulation.
- Limits: real loop() times depend on the code path (LCD writes only happen on a read pass) and on the I2C clock, the crystal error is not modeled, and the Timer1 ISR, TCCR1B/OCR1A setup and sleep code are not in the firmware. They exist only in the assembly check, which is a simulation too, with an assumed pass-time distribution.

### Battery life with sleep (estimate)
`sim_battery` estimates battery life for a device that is awake for part of each second and asleep the rest. These are estimates from assumed currents, not measurements. **The firmware does not sleep yet.** `src/main.cpp` is unchanged and polls `millis()`. The Timer1 tick and idle sleep in `test/assembly/timer_tick.S` are test programs for the simulator, not part of the firmware. This only shows what sleeping could give.

- Model: average current = f x awake + (1 - f) x sleep + LCD, where f is the awake fraction of each second. Life = battery mAh / average mA. The LCD logic and the backlight (if on) stay powered during sleep, so they are added to both states. All values are constants at the top of `test/simulations/sim_battery.cpp` and are printed at the start of each run.
- Assumed values: battery 2000 mAh (example capacity). From `sim_supply`: Uno board 45 mA awake, LCD logic 1.5 mA, backlight 20 mA. The DS18B20 is neglected (0.75 uA idle, 1 mA only while converting). Headline duty cycle: awake 100 ms of each 1000 ms (f = 0.10). The sweep covers f = 0.01 to 1.
- Uno board case: the regulator, USB chip and power LED keep drawing, so whole-board sleep current is assumed to be 30 mA (a guess, not a measured value).
- Bare ATmega328P case (no Uno board): awake 10 mA (assumed, 16 MHz at 5 V, because 45 mA is for the whole Uno board). Asleep 6 uA, assuming power-down sleep with the watchdog timer running as the wake-up source.
- Baseline check (f = 1, no sleep): Uno board 46.5 mA with the backlight off gives 43.0 h, and 66.5 mA with the backlight on gives 30.1 h. The bare chip without sleep would draw 11.5 mA (173.9 h) and 31.5 mA (63.5 h).
- Results at f = 0.10 (100 ms awake per second): Uno board 33.0 mA (60.6 h) backlight off, 53.0 mA (37.7 h) on. Bare chip 2.51 mA (798 h, 33 days) off, 22.5 mA (88.9 h) on. On the Uno board sleeping gives about 40 % more life at best (63 h at f = 0.01); the bare chip with the backlight off gives up to about 1245 h. The backlight costs the most once the chip sleeps: with it on, the bare chip is limited by the 20 mA backlight to under 93 h.
- Plots: `battery_life` (hours against awake fraction, four lines: Uno or bare chip, backlight off or on) and `battery_life_log` (same data as log10 hours, so the Uno lines and the bare chip lines are both readable).
- Limits: constant currents with no ramp, no wake-up time or sleep-entry cost, no battery voltage droop, derating or self-discharge, no regulator efficiency (a battery on 5 V directly is assumed), LCD kept on in every case, and a DS18B20 conversion takes up to 750 ms (the MCU would have to sleep while it converts, which is not modeled). The 30 mA, 10 mA and 6 uA values are guesses and the results scale directly with them.

### Dither details
Dither signal as simulated:

| Property | Value |
|---|---|
| Distribution | Triangular (TPDF), zero mean |
| Peak amplitude | ±1 LSB = ±4.883 mV |
| Peak-to-peak | 2 LSB = 9.77 mV |
| RMS | 0.408 LSB = 1.99 mV |
| Built from | Sum of two independent uniform sources, each ±0.5 LSB (±2.44 mV) |
| Time behavior | A new independent value for every sample, so it is white (uncorrelated between samples) |
| Frequency content | None to set. It is a per-sample random number, not a waveform |
| Where it enters | Added to the input voltage immediately before the quantizer |
| Generator | C++ `std::mt19937`, seed 12345 (reproducible runs) |
| Averaging | N = 64 samples per reading, plain mean of the integer codes |

- Type: triangular-PDF (TPDF) dither, +-1 LSB peak (2 LSB peak-to-peak), 0.408 LSB rms. Each dither value is the sum of two independent uniform random values, each within +-0.5 LSB.
- Generation: C++ `std::mt19937` with fixed seed 12345, so every run gives the same numbers.
- Where it is added: to the analog input voltage, before the ideal 10-bit quantizer (5 V reference, 1 LSB = 4.883 mV). A new dither value is drawn for every sample, then N = 64 samples are averaged.
- Why it works: without dither, a steady input produces the same code every time, so averaging 64 samples gives the same staircase and the quantization error (up to 0.5 LSB) stays. Dither makes the code toggle between neighbouring values in proportion to where the input sits between steps, so the average tracks the input with sub-LSB resolution. TPDF dither also makes the error power independent of the input level.
- Result (zoom sweep): RMS error 0.2886 LSB without dither (single or averaged) and 0.0598 LSB with dither averaged. Max error 0.5000 vs 0.2062 LSB.
- Trade-offs: see "Pros and cons of the dither settings used here" above.
- Assembly check: the dither was also written as an AVR assembly program (an LFSR driving the Timer0 PWM duty) and run on a simulated ATmega328P in simavr. Over the same 8 LSB sweep it gave 0.2886 LSB rms without dither and 0.0651 LSB rms (max 0.238) with it, against 0.0598 (max 0.206) for the C++ model above. Both dithered values are within random variation of the theoretical 0.0625. The dither it produces has 0.408 LSB rms and a triangular shape. One reading takes 6.75 ms of simulated time without dither and 7.27 ms with it. The analog dither path itself is still only modeled. See [test/assembly/README.md](test/assembly/README.md).
- Modeled, not measured: the dither source and ADC are simulated. In hardware you could drive a PWM pin (or a noise source) through an RC low-pass filter and sum it into the sensor node through a resistor. A PWM-plus-RC source is not truly random and its amplitude would need to be set and checked on the bench.

## Build and upload

These commands apply to the DS18B20 firmware only (`src/main.cpp` and `src/temperature.h`). The NTC, dither and assembly work in this repository is not part of that firmware and is not uploaded.

    pio run                 # compile the firmware for the Uno
    pio run -t upload       # compile, then write the program to the board over USB
    pio device monitor      # open a serial terminal to the board

`pio` is the command-line tool of [PlatformIO](https://platformio.org/), an embedded build system. It reads `platformio.ini`, which selects the Arduino Uno board and the Arduino framework and lists the three libraries the firmware needs (OneWire, DallasTemperature, LiquidCrystal_I2C). PlatformIO downloads the matching compiler, board support and libraries, so no separate toolchain setup is needed.

| Command | What it does | Why you run it |
|---|---|---|
| `pio run` | Compiles the firmware for the ATmega328P. | Confirms that the code builds with the real toolchain and libraries before touching hardware. |
| `pio run -t upload` | Compiles if needed, then transfers the program to the Uno through its USB bootloader. | Puts the firmware on the board. It replaces whatever program the board held before. |
| `pio device monitor` | Opens the board's USB serial port at 9600 baud (`monitor_speed` in `platformio.ini`). | Shows the temperature in °C and °F that the firmware prints once a second, the same values as on the LCD. Useful for debugging when the LCD is blank. |

**Status: not run.** None of these three commands has been run for this project. This work simulates the devices instead of connecting real ones: the firmware is compiled with `g++` against mock Arduino libraries and tested on the host, and the thermistor, ADC and AVR assembly work runs in models and on the `simavr` simulator. PlatformIO is not installed in the development environment and no board has been connected. The host tests show that the firmware logic behaves as intended. They do not show that the PlatformIO build succeeds or that the program runs on a real Uno. A first hardware test should start with `pio run`, then upload, then check the monitor and the LCD against a reference thermometer.

## Notes
- If the LCD is blank, adjust the contrast trimmer on the backpack, or change `LCD_ADDRESS` to `0x3F` in `src/main.cpp`.
- "Sensor error" means the DS18B20 is disconnected or the pull-up is missing.
- The DS18B20 is accurate to ±0.5 °C. Keep it away from the Uno's regulator, which warms the air around it.

## License
MIT. See `LICENSE`.
