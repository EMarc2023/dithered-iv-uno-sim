# Simulations

Host-side C++ simulations for the heat sensor project. They run on your computer, not on the Uno. Every number they produce is a modelled estimate built from assumed values, not a measurement. Each program prints the assumptions it uses at the top of its output.

Most simulations write CSV data to `../plots/` (that is `test/plots/`). The plotting tools in `../plotting-tools/` turn those CSVs into figures. See the top-level `README.md` for the project, the wiring and the interpretation of the results.

## Run

Run everything from this folder. The programs write to `../plots/` and the firmware simulation includes `../../src/main.cpp`, so another working directory fails.

    cd test/simulations
    g++ -std=c++17 -Wall -o sim_analog sim_analog.cpp && ./sim_analog

Replace `analog` with any name in the table below. Two exceptions:

- `sim_coupled` needs `-O2` (about 4 s, much slower without it): `g++ -O2 -std=c++17 -Wall -o sim_coupled sim_coupled.cpp && ./sim_coupled`
- `sim.cpp` needs the Arduino mocks on the include path: `g++ -std=c++17 -Wall -I../mock -o sim sim.cpp && ./sim`

The compiled binaries (`sim`, `sim_*`) are listed in the top-level `.gitignore`, so they are not committed.

From the repository root, `make test-sims` builds and runs all of them (except `sim.cpp`) in a scratch folder and fails if any CSV differs from the committed one in `test/plots/`.

## Programs

| File | What it models | Writes to `../plots/` |
|---|---|---|
| `sim.cpp` | The real firmware `src/main.cpp`, unmodified, against mock hardware (`../mock/`) and a fake clock. Prints one table of LCD and serial output for several sensor values. | nothing |
| `sim_analog.cpp` | TMP36, LM35 and a 10 kΩ NTC divider read by the Uno's 10-bit ADC: voltage, counts, recovered temperature, quantisation error, NTC current. | `analog.csv` |
| `sim_supply.cpp` | Static 5 V rail current, voltage drop and power for six load cases (backlight, DS18B20 conversion, bus low). | `supply.csv` |
| `sim_dither.cpp` | The ADC transfer characteristic with and without ±1 LSB triangular dither, averaged over 64 samples. | `dither.csv` |
| `sim_dither_temperature.cpp` | The NTC temperature estimate in °C with and without dither: a fine sweep around 25 °C and 85 °C, and the error over one ADC step from -10 to 120 °C. | `dither_temperature.csv`, `dither_temperature_hot.csv`, `dither_temperature_range.csv` |
| `sim_transient_supply.cpp` | Power-up inrush and ringing of the supply (series RLC), and the rail's response to a load step for three decoupling capacitors. | `inrush.csv`, `loadstep.csv`, `loadstep_summary.csv` |
| `sim_thermal.cpp` | DS18B20 thermal lag and self-heating: bare TO-92 package against a waterproof probe, after a room temperature step. | `thermal.csv` |
| `sim_coupled.cpp` | Supply rail droop feeding the ADC reference, plus self-heating, for a DS18B20, a TMP36 and an NTC divider at once. | `coupled.csv` |
| `sim_timer.cpp` | AVR Timer1 and Timer2 compare-value arithmetic at 16 MHz. Exits with a non-zero status if its own formula checks fail. | `timer.csv`, `timer_sweep.csv` |
| `sim_sampling.cpp` | `millis()` polling against a Timer1 flag, with an assumed loop pass time: interval, drift and latency. | `sampling.csv`, `sampling_hist.csv` |
| `sim_battery.cpp` | Battery life for a duty-cycled design (the firmware does not sleep yet). | `battery.csv` |

## Shared model headers

The formulas used by more than one simulation live in headers, so each is defined once and covered by a unit test in `../unit/`.

| Header | Contents | Used by |
|---|---|---|
| `analog_models.h` | Uno ADC, NTC divider, TMP36/LM35, DS18B20 quantisation, triangular dither | `sim_analog`, `sim_dither`, `sim_dither_temperature`, `sim_thermal`, `sim_coupled` |
| `supply_model.h` | Assumed board currents, source and pull-up values, total rail current | `sim_supply`, `sim_battery`, `sim_coupled`, `sim_transient_supply` |
| `models.h` | Series RLC supply rail and lumped thermal RC chain (RK4 integrator), assumed package values | `sim_transient_supply`, `sim_thermal`, `sim_coupled` |
| `timer_model.h` | AVR timer compare-value search | `sim_timer` |
| `battery_model.h` | Duty-cycle average current and battery life | `sim_battery` |
| `sampling_model.h` | Polling vs Timer1-flag sampling on a fake clock | `sim_sampling` |

## Rules for changes

- Keep a simulation's `main()` for printing and writing CSV files. Put formulas in a header so they can be unit tested.
- Results are reproducible. Random numbers use a fixed seed (12345).
- If you change a model or an assumed value, the CSV output changes and `make test-sims` fails until you rerun the affected simulations, run `python3 ../plotting-tools/make_svg.py`, and commit the new files in `../plots/`. The top-level `README.md` has a table of what to rerun after each change.
- `make lint` and `make format-check` cover this folder.

## Related folders

- `../plots/`: CSV output of these programs and the figures built from it.
- `../plotting-tools/`: turns the CSVs into SVG or PNG figures.
- `../mock/`: Arduino, OneWire, DallasTemperature, Wire and LiquidCrystal_I2C stand-ins used by `sim.cpp` and the firmware tests.
- `../assembly/`: AVR assembly programs that check the same models (NTC curve, dither, Timer1 tick) on a simulated ATmega328P.
- `../unit/`: unit tests, including tests for every header here.
