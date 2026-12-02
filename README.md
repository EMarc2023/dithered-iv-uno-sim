# Heat Sensor (Arduino Uno + DS18B20 + I2C LCD)

Reads room temperature once per second and shows it in °C and °F on a 16x2 I2C LCD and over serial (9600 baud).

The sensor in the build is a DS18B20, a digital temperature sensor with an internal 12-bit ADC. See "Two separate sensor paths" below for how it differs from the simulated NTC thermistor option.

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

Connections:

```
   Arduino Uno                         DS18B20
 +-------------+                    +-----------+
 |          5V |---+----------------| 3 VDD     |
 |             |   |                |           |
 |          D2 |---|----+-----------| 2 DATA    |
 |             |   |    |           |           |
 |         GND |---|----|-----+-----| 1 GND     |
 |             |   |    |     |     +-----------+
 |             |   +-[4.7k]-+ |
 |             |        (pull-up between 5V and D2)
 |             |
 |          A4 |------------------- LCD SDA
 |          A5 |------------------- LCD SCL
 |          5V |------------------- LCD VCC
 |         GND |------------------- LCD GND
 +-------------+
```

Circuit schematic:

```
 5V o---+-------------+---------------+------------o LCD VCC
        |             |               |
        |          [ 4.7k ]        DS18B20 pin 3 (VDD)
        |             |
        |             +-------------- DS18B20 pin 2 (DATA) --- D2
        |
 GND o--+-------------+---------------+------------o LCD GND
                      |
               DS18B20 pin 1 (GND)

 A4 o----------------------------------------------o LCD SDA
 A5 o----------------------------------------------o LCD SCL
```

LCD wiring at a glance:

```
 I2C backpack        Uno
 +---------+      +-------+
 | GND     |------| GND   |
 | VCC     |------| 5V    |
 | SDA     |------| A4    |
 | SCL     |------| A5    |
 +---------+      +-------+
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
 |  | ATmega328P                                | |         |   |
 |  |  [A->D] 10-bit ADC (A0-A5)                | |         |   |
 |  |         unused in this build              | |         |   |
 |  |  [D]    no DAC (PWM only: analogWrite,    | |         |   |
 |  |         8-bit, pins 3,5,6,9,10,11)        | |         |   |
 |  |  [D]    1-Wire on D2 ---------------------|-|--+      |   |
 |  |  [D]    I2C on A4 (SDA) / A5 (SCL) -------|-|--|--+   |   |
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
| `make test-asm` | Assembles the AVR routines in `test/assembly/` and runs them on a simulated ATmega328P (simavr): the NTC lookup for every ADC code, the 64-sample dithered ADC reading on a 401-point sweep, and the Timer1 tick against `millis()` polling (about 15 s). The first two must match their C++ references exactly, and all three must agree with the results in this README. |
| `make test-py` | Runs the Python tests (`test/unit/test_make_svg.py`). |
| `make lint` | Runs clang-tidy and cppcheck on `src/`, `test/simulations/`, `test/assembly/` and `test/unit/`, and ruff on `test/`. |
| `make format-check` | Fails if any C++ or Python file needs reformatting. `make format` fixes them. |

To change a dev tool version, edit the `dev` group in `pyproject.toml`, run `uv lock`, and commit `uv.lock`.

- `src/temperature.h` holds the hardware-independent firmware logic (sensor error check, °C to °F, LCD line formatting). `src/main.cpp` calls it. The firmware tests run `main.cpp` unmodified against the mocks in `test/mock/`, with a fake clock.
- The formulas the simulations share live in headers in `test/simulations/`, so each is defined once and unit tested:

| Header | Contents | Used by |
|---|---|---|
| `analog_models.h` | Uno ADC, NTC divider, TMP36/LM35, DS18B20 quantization, triangular dither | `sim_analog`, `sim_dither`, `sim_thermal`, `sim_coupled` |
| `supply_model.h` | Assumed board currents, source and pull-up values, total rail current | `sim_supply`, `sim_battery`, `sim_coupled`, `sim_transient_supply` |
| `models.h` | Series RLC supply rail and thermal RC chain (RK4) | `sim_transient_supply`, `sim_thermal`, `sim_coupled` |
| `timer_model.h` | AVR timer compare-value search | `sim_timer` |
| `battery_model.h` | Duty-cycle average current and battery life | `sim_battery` |
| `sampling_model.h` | Polling vs Timer1-flag sampling on a fake clock | `sim_sampling` |

- `test/assembly/` holds AVR assembly programs that run on simavr and are checked against the C++ models: an integer NTC lookup (exact match with its C++ reference for all 1024 ADC codes, within 0.07 °C of the floating point model between -10 and 50 °C) a 64-sample ADC reading with LFSR dither, and a Timer1 1 Hz tick compared with `millis()` polling. See [test/assembly/README.md](test/assembly/README.md).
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
| `g++ -std=c++17 -Wall -o sim_transient_supply sim_transient_supply.cpp && ./sim_transient_supply` | `test/plots/inrush.csv`, `test/plots/loadstep.csv`, `test/plots/loadstep_summary.csv` | Power-up ringing and load step vs capacitor. Needs the shared headers in this folder. |
| `g++ -std=c++17 -Wall -o sim_thermal sim_thermal.cpp && ./sim_thermal` | `test/plots/thermal.csv` | Bare TO-92 vs probe, step and self-heating. Needs the shared headers in this folder. |
| `g++ -O2 -std=c++17 -Wall -o sim_coupled sim_coupled.cpp && ./sim_coupled` | `test/plots/coupled.csv` | Rail droop + self-heating + ADC. About 4 s with `-O2` (much slower without). Needs the shared headers in this folder. |
| `g++ -std=c++17 -Wall -o sim_timer sim_timer.cpp && ./sim_timer` | `test/plots/timer.csv`, `test/plots/timer_sweep.csv` | Timer1/Timer2 compare-value arithmetic. Pure arithmetic, no `main.cpp`, no mocks. |
| `g++ -std=c++17 -Wall -o sim_sampling sim_sampling.cpp && ./sim_sampling` | `test/plots/sampling.csv`, `test/plots/sampling_hist.csv` | Polling vs Timer1-flag sampling with a fake clock and seeded loop() pass times. No `main.cpp`, no mocks. |
| `g++ -std=c++17 -Wall -o sim_battery sim_battery.cpp && ./sim_battery` | `test/plots/battery.csv` | Duty-cycle battery life estimate (assumed currents, 2000 mAh). Pure arithmetic, no `main.cpp`, no mocks. |

Plotting (run in `test/plotting-tools/`):

| Command | Generates | Notes |
|---|---|---|
| `python3 make_svg.py` | `test/plots/analog_voltage.svg`, `analog_counts.svg`, `analog_error.svg`, `ntc_current.svg`, `ntc_calibration.svg`, `supply_current.svg`, `supply_power.svg`, `dither_transfer.svg`, `dither_error.svg`, `dither_compare.svg`, `inrush_voltage.svg`, `inrush_current.svg`, `loadstep_dip.svg`, `loadstep_peak.svg`, `loadstep_settle.svg`, `thermal_step.svg`, `thermal_lag.svg`, `thermal_selfheat.svg`, `coupled_rail.svg`, `coupled_tmp36_stack.svg`, `coupled_total.svg`, `timer_error.svg`, `timer_reach.svg`, `sampling_interval.svg`, `sampling_drift.svg`, `sampling_hist.svg`, `battery_life.svg`, `battery_life_log.svg` | Standard library only. Only reads the CSVs, so the CSVs must already exist. |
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
| `sim_transient_supply.cpp` | `sim_transient_supply`, then `make_svg.py` |
| `sim_thermal.cpp` | `sim_thermal`, then `make_svg.py` |
| `sim_coupled.cpp` | `sim_coupled`, then `make_svg.py` |
| `sim_timer.cpp` | `sim_timer`, then `make_svg.py` |
| `sim_sampling.cpp` | `sim_sampling`, then `make_svg.py` |
| `sim_battery.cpp` | `sim_battery`, then `make_svg.py` |
| `models.h` (shared RLC and thermal models, package values) | all three of `sim_transient_supply`, `sim_thermal`, `sim_coupled`, then `make_svg.py` |
| `analog_models.h` | `sim_analog`, `sim_dither`, `sim_thermal`, `sim_coupled`, then `make_svg.py` |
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
- Limits: a 16 MHz that is exactly 16 MHz (a real resonator is off by tens to hundreds of ppm, which shifts every period by the same amount), no interrupt entry latency in the model itself (the assembly check measures it: about 2 cycles of jitter), no register-level behaviour in the model itself.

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
`sim_battery` estimates battery life for a device that is awake for part of each second and asleep the rest. These are estimates from assumed currents, not measurements. **The firmware does not sleep yet.** The timer tick and sleep firmware work (ideas 1 and 2) has not been implemented, and `src/main.cpp` is unchanged. This only shows what sleeping could give.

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
    pio run -t upload
    pio device monitor

## Notes
- If the LCD is blank, adjust the contrast trimmer on the backpack, or change `LCD_ADDRESS` to `0x3F` in `src/main.cpp`.
- "Sensor error" means the DS18B20 is disconnected or the pull-up is missing.
- The DS18B20 is accurate to ±0.5 °C. Keep it away from the Uno's regulator, which warms the air around it.

## License
MIT. See `LICENSE`.
