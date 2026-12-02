# Requirements Document: Temperature measurement (DS18B20 firmware)

> **Retrospective document.** Written on 2026-12-03 from the existing code and tests. The firmware was not built from this spec; this spec describes what the firmware already does and what is still open. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, and cites evidence in the repository.

## Introduction
The build reads a DS18B20 digital temperature sensor on an Arduino Uno once per second and shows the result in °C and °F on a 16x2 I2C LCD and on the serial port. The sensor digitizes the temperature itself (12-bit internal ADC), so the Uno's own ADC is not used. The firmware is `src/main.cpp`; its hardware-independent logic is `src/temperature.h`. It is tested on the host against mocks (`test/mock/`) with a fake clock. It has not been built with PlatformIO or run on a board in this environment.

## Glossary
- **Reading:** the value `getTempCByIndex(0)` returns for the result of the previous conversion request.
- **Sentinel:** -127.0 °C (sensor disconnected) or 85.0 °C (the DS18B20 power-on value when no conversion finished).
- **Mock:** a stand-in for an Arduino library in `test/mock/`.

## Requirements

### Requirement 1: Periodic, non-blocking measurement
**User Story:** As a user, I want a fresh temperature every second without the sketch freezing, so that the display stays current and responsive.

#### Acceptance Criteria
1.1 WHEN the sketch starts, THE SYSTEM SHALL set the DS18B20 to 12-bit resolution, disable the blocking wait for conversions, and request a first conversion. **[Implemented]** Evidence: `src/main.cpp` (`setup`), test `first_conversion_is_ready_at_first_read`.

1.2 WHEN at least 1000 ms have passed since the last read, THE SYSTEM SHALL read the result of the previous conversion, request the next conversion, and update the outputs. **[Implemented]** Evidence: `src/main.cpp` (`loop`), tests `loop_reads_exactly_at_interval`, `loop_reads_once_per_interval`.

1.3 WHEN less than 1000 ms have passed since the last read, THE SYSTEM SHALL produce no output. **[Implemented]** Evidence: test `loop_does_not_read_before_interval`.

1.4 THE SYSTEM SHALL NOT block `loop()` while the sensor converts. **[Implemented]** Evidence: `setWaitForConversion(false)` in `src/main.cpp`. The 750 ms conversion time at 12 bits is shorter than the 1000 ms interval, so the result is ready at the next read.

### Requirement 2: Display of the reading
**User Story:** As a user, I want to see the temperature in both Celsius and Fahrenheit on the LCD and the serial monitor, so that I can read it at the device or on a computer.

#### Acceptance Criteria
2.1 WHEN a valid reading is available, THE SYSTEM SHALL print `<C> C / <F> F` with one decimal place on the serial port at 9600 baud. **[Implemented]** Evidence: `src/main.cpp`, test `normal_reading_goes_to_serial_and_lcd`.

2.2 WHEN a valid reading is available, THE SYSTEM SHALL show `Room temp` on LCD line 1 and `<C> C  <F> F` on LCD line 2, each padded to 16 characters. **[Implemented]** Evidence: tests `normal_reading_goes_to_serial_and_lcd`, `pad_line_pads_short_text`, `format_reading_layout`.

2.3 THE SYSTEM SHALL show readings from -55 °C to 125 °C (the DS18B20 range) within the 16 columns of the display. **[Implemented]** Evidence: tests `sensor_range_extremes_fit_the_row`, `format_reading_fits_sensor_range_extremes`.

2.4 WHEN a shorter text replaces a longer one on a line, THE SYSTEM SHALL leave no characters from the old text. **[Implemented]** Evidence: tests `shorter_text_overwrites_longer_text`, `pad_line_keeps_exact_width_text`.

2.5 THE SYSTEM SHALL display negative and zero readings correctly. **[Implemented]** Evidence: tests `negative_reading`, `zero_reading_is_valid`, `hot_reading_fills_the_row`.

2.6 THE SYSTEM SHALL compute Fahrenheit as C x 9 / 5 + 32. **[Implemented]** Evidence: `src/temperature.h`, tests `fahrenheit_reference_points`, `fahrenheit_is_monotonic`.

### Requirement 3: Sensor errors
**User Story:** As a user, I want a clear message when the sensor is missing or has not produced a value, so that I do not read a false temperature.

#### Acceptance Criteria
3.1 WHEN the reading is -127.0 °C or 85.0 °C, THE SYSTEM SHALL print `Sensor error` on the serial port and show `Room temp` and `Sensor error` on the LCD. **[Implemented]** Evidence: `src/temperature.h` (`isSensorError`), tests `disconnected_sensor_shows_error`, `power_on_default_is_treated_as_error`, `sensor_error_detects_disconnected`, `sensor_error_detects_power_on_default`.

3.2 WHEN a valid reading follows an error, THE SYSTEM SHALL return to the normal display. **[Implemented]** Evidence: test `recovers_after_sensor_error`.

3.3 THE SYSTEM SHALL treat only the two sentinel values as errors. **[Implemented]** Evidence: tests `sensor_error_accepts_normal_readings`, `sensor_error_only_matches_exact_sentinels`. Known consequence: a true reading of exactly 85.0 °C is also reported as an error.

3.4 WHEN no DS18B20 is found at start-up, THE SYSTEM SHALL print `No DS18B20 found. Check wiring and pull-up resistor.` on the serial port. **[Implemented]** Evidence: test `setup_reports_missing_sensor`. WHEN a sensor is found, THE SYSTEM SHALL print nothing at start-up (test `setup_is_silent_when_sensor_found`).

### Requirement 4: Start-up display
**User Story:** As a user, I want to see that the device is alive before the first reading, so that I know the display works.

#### Acceptance Criteria
4.1 WHEN the sketch starts, THE SYSTEM SHALL initialize the LCD, turn on the backlight, and show `Room temp sensor` and `Starting...`. **[Implemented]** Evidence: test `setup_shows_startup_banner`.

### Requirement 5: Testability without hardware
**User Story:** As a developer, I want to test the firmware on a computer, so that changes can be checked quickly and in CI.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL keep the error check, the Fahrenheit conversion and the LCD line formatting in `src/temperature.h` with no dependency on Arduino headers. **[Implemented]** Evidence: `src/temperature.h`, `test/unit/test_temperature.cpp`.

5.2 THE SYSTEM SHALL build `src/main.cpp` unmodified against the mocks in `test/mock/` and a fake clock. **[Implemented]** Evidence: `test/unit/test_firmware.cpp`, `test/mock/DallasTemperature.h`, `test/simulations/sim.cpp`.

5.3 THE SYSTEM SHALL handle truncation and zero-size buffers safely in the formatting helpers. **[Implemented]** Evidence: tests `pad_line_truncates_long_text`, `pad_line_size_zero_writes_nothing`, `pad_line_size_one_gives_empty_string`, `format_reading_truncates_instead_of_overflowing`.

### Requirement 6: Configuration
**User Story:** As a builder, I want the pin, LCD address and resolution in one place, so that I can adapt the sketch to my wiring.

#### Acceptance Criteria
6.1 THE SYSTEM SHALL define the 1-Wire pin (D2), the LCD I2C address (0x27, with 0x3F noted as the usual alternative), the LCD size (16x2), the sensor resolution (12 bits) and the read interval (1000 ms) as named constants in `src/main.cpp`. **[Implemented]** Evidence: `src/main.cpp`.

### Requirement 7: Verification on real hardware
**User Story:** As the owner, I want the firmware shown to work on an Uno, so that the claims about the build rest on a measurement.

#### Acceptance Criteria
7.1 WHEN the project is built with `pio run` for the `uno` environment, THE SYSTEM SHALL compile without errors. **[Planned]** Not done: PlatformIO is not installed in the development environment.

7.2 WHEN the firmware runs on an Uno with a DS18B20 and an LCD, THE SYSTEM SHALL show a temperature within the sensor's stated ±0.5 °C of a reference thermometer. **[Planned]** Not done: no hardware measurement exists in the repository.

7.3 WHEN `millis()` wraps after about 49.7 days, THE SYSTEM SHALL keep reading once per second. **[Planned]** The code uses an unsigned subtraction, which is correct by arithmetic, but the host mock uses a 64-bit `unsigned long`, so the wrap is not tested.

### Requirement 8: Low power
**User Story:** As a battery user, I want the device to sleep between readings, so that it runs longer.

#### Acceptance Criteria
8.1 WHILE waiting between readings, THE SYSTEM SHALL put the ATmega328P to sleep. **[Planned]** Not implemented: the firmware busy-polls `millis()`. See `.kiro/specs/sampling-and-timing/requirements.md` and the estimate model `test/simulations/sim_battery.cpp`.
