# Design Document: Temperature measurement (DS18B20 firmware)

> **Retrospective document.** It describes the code as it is on 2026-12-03. It was not written before the code.

## Overview
A single Arduino sketch, `src/main.cpp`, polls `millis()` and runs one read cycle per second. Pure logic is separated into `src/temperature.h` so it can be tested on the host. All hardware access goes through four Arduino libraries, which the host tests replace with mocks.

## Architecture

```
 DS18B20 --1-Wire (PD2/D2, 4.7k pull-up)--> OneWire --> DallasTemperature
                                                              |
                                                       src/main.cpp  (setup, loop)
                                                        |          |          |
                                       temperature.h (pure logic)  Serial   LiquidCrystal_I2C --TWI (PC4/PC5)--> LCD
```

| Component | File | Role |
|---|---|---|
| Sketch | `src/main.cpp` | `setup()` and `loop()`, timing, wiring of the pieces |
| Pure logic | `src/temperature.h` | `isSensorError`, `celsiusToFahrenheit`, `padLine`, `formatReading` in namespace `temperature` |
| Arduino libraries | `platformio.ini` (`OneWire`, `DallasTemperature`, `LiquidCrystal_I2C`) | sensor and display drivers, downloaded by PlatformIO |
| Mocks | `test/mock/Arduino.h`, `DallasTemperature.h`, `LiquidCrystal_I2C.h`, `OneWire.h`, `Wire.h` | host stand-ins: fake clock `g_us`, serial buffer, LCD rows, a DS18B20 that finishes a conversion 750 ms after a request |

## Sequence of one read cycle
1. `loop()` returns at once if `millis() - lastRead < 1000`.
2. It stores `lastRead = millis()`.
3. `getTempCByIndex(0)` returns the result of the conversion requested one cycle earlier. `requestTemperatures()` starts the next one without waiting.
4. If `isSensorError(c)`: write `Sensor error` to serial and LCD, return.
5. Otherwise compute °F, format both numbers with `dtostrf` (one decimal), print to serial, and write the two LCD lines through `padLine` and `formatReading`.

Timing: a 12-bit conversion takes up to 750 ms, the interval is 1000 ms, so the value read in step 3 is always complete.

## Interfaces (`namespace temperature`)
| Function | Contract |
|---|---|
| `isSensorError(float c)` | true for exactly -127.0 or 85.0 |
| `celsiusToFahrenheit(float c)` | `c * 9 / 5 + 32` |
| `padLine(char *out, size_t size, const char *text)` | pad with spaces to `size - 1`, truncate if longer, write nothing if `size == 0` |
| `formatReading(char *out, size_t size, const char *c, const char *f)` | `"%s C  %s F"` |

## Data
No persistent data. Constants in `src/main.cpp`: `ONE_WIRE_PIN = 2`, `LCD_ADDRESS = 0x27`, `LCD_COLS = 16`, `LCD_ROWS = 2`, `SENSOR_RESOLUTION = 12`, `READ_INTERVAL_MS = 1000`. One global `lastRead`.

## Error handling
- Missing or unconverted sensor: the two sentinel values show `Sensor error` and the loop continues. The next valid reading clears it.
- No device at start-up: a serial message, then normal operation (the loop will then show `Sensor error`).
- Formatting helpers never write outside the buffer.
- Not handled: a reading that is valid but out of the sensor's range; CRC checking is left to the DallasTemperature library and was not examined here.

## Testing strategy
| Layer | Where | What it covers |
|---|---|---|
| Pure logic | `test/unit/test_temperature.cpp` | sentinels, Fahrenheit, padding, formatting, buffer limits |
| Sketch end to end | `test/unit/test_firmware.cpp` | start-up output, timing, normal and error readings, recovery, range extremes, text overwrite |
| Table of sample outputs | `test/simulations/sim.cpp` (`make` does not run it; the README documents the command) | prints a table for several inputs |
| Hardware | none | see requirements 7.1 to 7.3 |

Run with `make test-cpp`.

## Limitations
- Tested only against mocks. The mocks follow the library behaviour the sketch relies on; they are not the libraries.
- `millis()` is 64-bit on the host and 32-bit on the Uno, so the wrap-around is untested.
- The sketch busy-polls, so the CPU never sleeps (`.kiro/specs/sampling-and-timing/design.md`).
