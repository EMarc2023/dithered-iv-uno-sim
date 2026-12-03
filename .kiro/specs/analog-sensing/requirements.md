# Requirements Document: Analog sensing (NTC thermistor, ADC dithering, calibration)

> **Retrospective document.** Written on 2026-12-03 from the existing code, tests and `README.md`. The work was not built from this spec. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, with evidence. **Nothing in this spec is part of the firmware.** The real build uses the DS18B20 (see `.kiro/specs/temperature-measurement/requirements.md`). The NTC path exists as a C++ model, plots, and an AVR assembly routine verified on the simulator. Every number is modelled, not measured.

## Introduction
An NTC thermistor in a voltage divider would feed the Uno's 10-bit ADC. This spec covers the model of that chain, the calibration curve, an integer conversion routine for the ATmega328P, and ADC dithering with 64-sample averaging, which recovers resolution finer than one ADC step from an ideal quantiser.

## Glossary
- **NTC:** negative temperature coefficient thermistor, modelled with the beta equation (R25 = 10 kΩ, B = 3950).
- **Divider:** 5 V, NTC, node A0, 10 kΩ fixed resistor, GND. The voltage at A0 is the drop across the fixed resistor.
- **LSB:** one ADC code step. 5 V / 1024 = 4.883 mV.
- **Dither:** a small signal added to the ADC input before conversion. Here it is triangular, peak ±1 LSB, 0.408 LSB rms.
- **TPDF:** triangular probability density function.
- **Code:** the 10-bit ADC result, 0 to 1023.

## Requirements

### Requirement 1: NTC signal chain model
**User Story:** As a learner, I want the chain from air temperature to ADC counts modelled step by step, so that I can see what each stage does.

#### Acceptance Criteria
1.1 THE SYSTEM SHALL model the resistance of the NTC, the divider current, the voltage at A0, the ADC code, and the temperature recovered from that code. **[Implemented]** (as a simulation) Evidence: `test/simulations/analog_models.h`, `test/simulations/sim_analog.cpp`, tests `ntc_resistance_is_r25_at_25c`, `ntc_divider_at_25c_is_half_scale`, `ntc_current_equals_voltage_over_fixed_resistor`, `ntc_temperature_inverts_resistance`.

1.2 THE SYSTEM SHALL show that the divider voltage rises monotonically with temperature and stays between 0 V and 5 V from -40 °C to 125 °C. **[Implemented]** Evidence: tests `ntc_divider_voltage_rises_with_temperature_and_stays_in_range`, `ntc_resistance_falls_as_temperature_rises`.

1.3 THE SYSTEM SHALL recover temperature from an ADC code within 0.07 °C from -10 °C to 50 °C, limited by quantisation. **[Implemented]** Evidence: tests `ntc_round_trip_error_in_documented_range_stays_below_0_07c`, `ntc_round_trip_through_adc_is_within_a_tenth_of_a_degree_from_0_to_50c`.

1.4 WHERE an NTC thermistor is fitted to A0, THE SYSTEM SHALL read it with the ADC and show the temperature on the LCD. **[Planned]** Not implemented. No firmware, wiring or mock exists for it. Optional: the project may never build it.

### Requirement 2: Published calibration curve
**User Story:** As a learner, I want the current and voltage to temperature curve published, so that I can check a real thermistor against it.

#### Acceptance Criteria
2.1 THE SYSTEM SHALL publish, from -10 °C to 50 °C, the NTC resistance, divider current, voltage at A0, ADC code and recovered temperature, as a table and as plots. **[Implemented]** Evidence: `README.md` ("NTC calibration curve"), `test/plots/analog.csv`, `test/plots/ntc_current.svg`, `test/plots/ntc_calibration.svg`.

2.2 THE SYSTEM SHALL state that the curve comes from the beta model and not from measurements. **[Implemented]** Evidence: `README.md` ("The curve comes from the beta model, not from measurements").

2.3 THE SYSTEM SHALL also model the TMP36 and LM35 analog sensors for comparison. **[Implemented]** Evidence: `test/simulations/sim_analog.cpp`, tests `tmp36_and_lm35_voltages`, `tmp36_one_count_is_0_488c`, `lm35_cannot_read_negative_on_a_single_supply`.

### Requirement 3: Calibration against a real thermistor
**User Story:** As a builder, I want a way to calibrate a real thermistor, so that its readings are better than the datasheet model.

#### Acceptance Criteria
3.1 THE SYSTEM SHALL describe a calibration method: compare against a reference thermometer at two or more temperatures and fit R25 and B, or use the Steinhart-Hart equation with three points. **[Implemented]** (documentation only) Evidence: `README.md` ("NTC calibration curve").

3.2 THE SYSTEM SHALL provide a tool that fits R25 and B (or Steinhart-Hart coefficients) from measured points. **[Planned]** Not implemented.

3.3 WHEN a physical NTC has been measured against a reference, THE SYSTEM SHALL record the fitted constants and the residual error. **[Planned]** No thermistor has been measured.

### Requirement 4: Integer NTC conversion for the ATmega328P
**User Story:** As a learner of AVR assembly, I want the ADC-to-temperature step done with integers, so that it runs on a chip with no floating-point unit.

#### Acceptance Criteria
4.1 THE SYSTEM SHALL convert an ADC code to temperature in units of 1/16 °C (the DS18B20 format) using a 62-entry table with one node every 16 codes and linear interpolation, for codes 25 to 989 (-40 °C to 125 °C), and return 0x8000 for any other code. **[Implemented]** (on the simulator) Evidence: `test/assembly/ntc_lookup.S`, `test/assembly/ntc_fixed.h`, tests `codes_outside_the_range_are_rejected`, `range_edges_are_accepted`, `supported_range_is_minus_40_to_125_c`.

4.2 THE SYSTEM SHALL return exactly the same value as the C++ reference for all 1024 codes. **[Implemented]** Evidence: `test/assembly/ntc_harness.cpp` (run by `make test-asm`).

4.3 THE SYSTEM SHALL stay within 0.07 °C of the floating-point model from -10 °C to 50 °C, 0.16 °C from -20 °C to 85 °C, and 1.1 °C over the full range, where one ADC code is already larger than 1.1 °C at the hot end. **[Implemented]** Evidence: tests `error_in_the_documented_range_is_below_0_07_c`, `error_from_minus_20_to_85_c_is_below_0_16_c`, `error_over_the_full_range_is_below_1_1_c_where_one_adc_code_is_over_one_degree`.

4.4 THE SYSTEM SHALL take a constant 66 clock cycles (CALL and RET included) for any code in range. **[Implemented]** Evidence: `test/assembly/ntc_harness.cpp` output.

4.5 THE SYSTEM SHALL preserve the registers the avr-gcc calling convention requires and return with r1 equal to zero. **[Implemented]** Evidence: `test/assembly/ntc_harness.cpp`.

4.6 THE SYSTEM SHALL generate the lookup table from the C++ model and fail a check if the committed copy is stale. **[Implemented]** Evidence: `test/assembly/gen_ntc_table.cpp`, `make test-tables`, tests `table_nodes_equal_the_rounded_model_values`, `table_is_strictly_increasing`, `largest_table_step_keeps_the_16_bit_interpolation_safe`.

4.7 THE SYSTEM SHALL use the integer routine in the firmware. **[Planned]** Not implemented. The routine runs only on the simulator.

### Requirement 5: ADC dithering model
**User Story:** As a learner, I want to see what dither does to a quantised measurement, so that I understand when it helps and what it costs.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL model a triangular dither of ±1 LSB peak (0.408 LSB rms, zero mean) added to the input before an ideal 10-bit quantiser, with 64 samples averaged, using a fixed seed. **[Implemented]** (as a simulation) Evidence: `test/simulations/sim_dither.cpp`, `test/simulations/analog_models.h`, tests `dither_is_bounded_zero_mean_with_rms_0_408`, `dither_is_reproducible_for_the_same_seed`.

5.2 THE SYSTEM SHALL report, over an 8 LSB sweep in 0.02 LSB steps, an rms error of 0.2886 LSB (max 0.5000) without dither and 0.0598 LSB (max 0.2062) with dither. **[Implemented]** Evidence: `test/plots/dither.csv`, `README.md` ("Dither details"), tests `dithered_average_recovers_a_value_between_codes`, `dithered_average_beats_plain_rounding_across_the_step`.

5.3 THE SYSTEM SHALL state the costs of the dither: 64 conversions per reading, extra noise on each single sample, error falling only as 1/sqrt(N), bias near the rails, and the need for a dither source. **[Implemented]** Evidence: `README.md` ("Pros and cons of the dither settings used here").

5.4 THE SYSTEM SHALL state that the model is an ideal quantiser without ADC noise and that dithering improves resolution, not accuracy. **[Implemented]** Evidence: `README.md` ("Interpretation").

5.5 THE SYSTEM SHALL show the effect of the dither on the NTC temperature estimate in °C, as estimated against true (modelled) temperature with an ideal reference line, for undithered and dithered 64-sample readings, and state the size of one ADC code in °C. **[Implemented]** (as a simulation) Evidence: `test/simulations/sim_dither_temperature.cpp`, `test/plots/dither_temperature.csv`, `test/plots/dither_temperature_hot.csv`, `test/plots/dither_temperature_range.csv`, `test/plots/dither_temperature_estimate.svg`, `README.md` ("Why dithering matters for a temperature reading"), tests `TestDitherTemperatureSection`, `ntc_temperature_from_counts_agrees_with_from_code_for_every_code`.

5.6 THE SYSTEM SHALL convert a dithered 64-sample reading to °C on the ATmega328P, keeping the fractional part of the ADC average. **[Planned]** Not implemented. `adc_oversample.S` and `ntc_lookup.S` are verified separately and are not chained; `ntc_lookup.S` takes a whole ADC code.

### Requirement 6: Dithered oversampling in AVR assembly
**User Story:** As a learner of AVR assembly, I want the dithering written for the chip, so that I see its real cost in cycles and bytes.

#### Acceptance Criteria
6.1 THE SYSTEM SHALL sum 64 ADC readings into a 16-bit result, with the dither made by a 16-bit Galois LFSR (taps 0xB400, seed 0xACE1) driving the Timer0 PWM duty OCR0A = b1 + b2 + 1, where b1 and b2 are uniform 7-bit values. **[Implemented]** (on the simulator) Evidence: `test/assembly/adc_oversample.S`, `test/assembly/adc_oversample_ref.h`, tests `lfsr_has_the_maximal_period_65535_and_never_hits_zero`, `sum_fits_in_16_bits_even_at_full_scale`, `ocr_values_never_wrap_around`.

6.2 THE SYSTEM SHALL produce the same sums and the same OCR0A sequence as the C++ reference for every reading of a 401-point sweep. **[Implemented]** Evidence: `test/assembly/adc_harness.cpp` (run by `make test-asm`).

6.3 THE SYSTEM SHALL produce a dither with mean within 0.005 LSB of zero, rms 0.408 LSB, 75 % of values inside ±0.5 LSB, and lag-1 autocorrelation below 0.02. **[Implemented]** Evidence: `test/assembly/adc_harness.cpp`, tests `dither_is_zero_mean_with_rms_0_408_lsb_and_triangular_shape`, `successive_dither_values_are_nearly_uncorrelated`.

6.4 THE SYSTEM SHALL give an averaged-error rms within 0.015 LSB of the C++ model (measured: 0.0651 against 0.0598 LSB rms, both within random variation of the theoretical 0.0625). **[Implemented]** Evidence: `test/assembly/adc_harness.cpp`.

6.5 THE SYSTEM SHALL report the simulated time of one reading: 107,928 cycles (6.75 ms) without dither and 116,308 cycles (7.27 ms) with it. **[Implemented]** Evidence: `test/assembly/adc_harness.cpp` output, `test/assembly/README.md`.

6.6 THE SYSTEM SHALL include a physical dither network (PWM pin, RC filter, summing resistor) with a measured amplitude. **[Planned]** Not built. The harness assumes 128 OCR0A counts equal 1 LSB at the ADC input, which is an assumption and not a design.

### Requirement 7: Error budget of an analog build
**User Story:** As a learner, I want the error sources added up, so that I know which one dominates.

#### Acceptance Criteria
7.1 THE SYSTEM SHALL separate the reading error into thermal lag, self-heating, reference droop and ADC error for a DS18B20, a TMP36 and an NTC divider sharing one 5 V rail. **[Implemented]** (as a simulation) Evidence: `test/simulations/sim_coupled.cpp`, `test/plots/coupled.csv`, `README.md` ("Coupled").

7.2 THE SYSTEM SHALL show that a ratiometric NTC divider has no reference-droop error while an absolute-output TMP36 does. **[Implemented]** Evidence: `test/plots/coupled.csv`, `README.md` ("Coupled").

### Requirement 8: Real ADC characterisation
**User Story:** As the owner, I want the model compared with the real converter, so that the claims about quantisation rest on measurement.

#### Acceptance Criteria
8.1 WHEN a constant voltage is applied to an Uno's ADC, THE SYSTEM SHALL have its code-transition behaviour measured and compared with the model's round-to-nearest rule (simavr truncates and cannot settle this). **[Planned]** Not done.

8.2 THE SYSTEM SHALL have the real ADC's noise, offset and reference droop measured and compared with the ideal-quantiser model. **[Planned]** Not done.
