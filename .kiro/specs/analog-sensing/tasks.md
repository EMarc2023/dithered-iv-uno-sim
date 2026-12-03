# Implementation Plan: Analog sensing (NTC thermistor, ADC dithering, calibration)

> **Retrospective document.** Written on 2026-12-03. Checked tasks record work that already exists, with evidence. Unchecked tasks are open and are not committed to. The work was not planned in this form beforehand.

## Completed

- [x] 1. NTC divider model, calibration table and plots
  - Evidence: `test/simulations/analog_models.h`, `test/simulations/sim_analog.cpp`, `test/plots/analog.csv`, `test/plots/ntc_calibration.svg`, `test/plots/ntc_current.svg`; commit `8e9c431`.
  - _Requirements: 1.1, 1.2, 1.3, 2.1, 2.2, 2.3_

- [x] 2. Document a calibration method
  - Evidence: `README.md` ("NTC calibration curve"). Documentation only.
  - _Requirements: 3.1_

- [x] 3. Integer NTC lookup in AVR assembly, with a generated table, a bit-exact C++ reference and a simavr harness
  - Evidence: `test/assembly/ntc_lookup.S`, `gen_ntc_table.cpp`, `ntc_fixed.h`, `ntc_harness.cpp`, `test/unit/test_ntc_fixed.cpp`; commit `8fbab2a`. Result: 0 mismatches over 1024 codes, 66 cycles.
  - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.5, 4.6_

- [x] 4. ADC dither model and its published results
  - Evidence: `test/simulations/sim_dither.cpp`, `test/plots/dither.csv`, `test/plots/dither_compare.svg`, `README.md` ("Dither details"); commits `da4adc8`, `03cd128`.
  - _Requirements: 5.1, 5.2, 5.3, 5.4_

- [x] 5. 64-sample dithered ADC reading in AVR assembly, with an LFSR dither source, a C++ reference and a simavr harness
  - Evidence: `test/assembly/adc_oversample.S`, `adc_oversample_ref.h`, `adc_harness.cpp`, `test/unit/test_adc_oversample_ref.cpp`; commit `52253cc`. Result: exact match, rms error 0.0651 LSB against 0.0598 LSB for the model.
  - _Requirements: 6.1, 6.2, 6.3, 6.4, 6.5_

- [x] 6. Error budget of the analog build (thermal lag, self-heating, reference droop, ADC)
  - Evidence: `test/simulations/sim_coupled.cpp`, `test/plots/coupled.csv`.
  - _Requirements: 7.1, 7.2_

- [x] 7. Show the dither effect in °C: estimated against true temperature, with an ideal line
  - Evidence: `test/simulations/sim_dither_temperature.cpp`, `test/plots/dither_temperature.csv`, `test/plots/dither_temperature_hot.csv`, `test/plots/dither_temperature_range.csv`, `test/plots/dither_temperature_estimate.svg`, `test/plots/dither_temperature_estimate_hot.svg`, `test/plots/dither_temperature_resolution.svg`, `README.md` ("Why dithering matters for a temperature reading"), `test/unit/test_docs.py`, `test/unit/test_analog_models.cpp`. Modelled only.
  - _Requirements: 5.5_

## Outstanding

- [ ] 8. Read an NTC on A0 in the firmware and show it on the LCD (optional)
  - Why open: not implemented, and not required for the DS18B20 build. Needs wiring (10 kΩ NTC and 10 kΩ fixed resistor), firmware, a mock for `analogRead`, and tests.
  - _Requirements: 1.4_

- [ ] 9. Use the integer NTC routine from the firmware
  - Why open: the routine is verified on the simulator only. It would be linked into a sketch (it follows the avr-gcc calling convention) after task 7.
  - _Requirements: 4.7_

- [ ] 10. Write a tool that fits R25 and B (or Steinhart-Hart coefficients) from measured points
  - Why open: the method is described in `README.md` and no code exists.
  - Done when: a script with a unit test recovers known constants from synthetic data.
  - _Requirements: 3.2_

- [ ] 11. Calibrate a physical thermistor against a reference thermometer
  - Why open: no thermistor has been measured.
  - Done when: fitted constants and residual error are recorded.
  - _Requirements: 3.3_

- [ ] 12. Build the dither network and measure its amplitude
  - Why open: the PWM, RC filter and summing resistor are only a harness assumption (128 OCR0A counts = 1 LSB).
  - Done when: the amplitude at the ADC input is measured and the dithered error is measured on a board.
  - _Requirements: 6.6_

- [ ] 13. Measure the real ADC's transfer behaviour, noise and offset
  - Why open: simavr cannot settle round-to-nearest versus truncation, and the model is an ideal quantiser.
  - Done when: measured code transitions and noise are compared with the model and the difference is documented.
  - _Requirements: 8.1, 8.2_

- [ ] 14. Convert a dithered 64-sample ADC reading to °C on the ATmega328P
  - Why open: `adc_oversample.S` returns the sum (code × 64) and `ntc_lookup.S` takes a whole code. Interpolating between table entries with the 6 fractional bits is not written.
  - Done when: an assembly routine matches a bit-exact C++ reference over a stated sweep on simavr, and its error against the floating-point model is recorded.
  - _Requirements: 5.6_
