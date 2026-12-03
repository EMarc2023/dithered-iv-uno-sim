# Design Document: Project overview and system architecture

> **Retrospective document.** It describes the repository as it is on 2026-12-03.

## System context
```
                         REAL BUILD (runs on a board)                              NOT REAL (host and simulator only)
 +--------------------------------------------------------+   +-----------------------------------------------------------------+
 | DS18B20 --1-Wire (D2)--> Uno / ATmega328P --I2C--> LCD |   | NTC divider model -> ADC model -> dither -> timing -> battery   |
 |                              |                         |   | supply, thermal and coupled-error models                         |
 |                           Serial 9600                  |   | AVR assembly on simavr, checked against C++ references           |
 |        src/main.cpp + src/temperature.h               |   |        test/simulations/  test/assembly/  test/plots/            |
 +--------------------------------------------------------+   +-----------------------------------------------------------------+
                          |                                                         |
                          +-------------------- tested and checked by -------------+
                                    test/unit/  test/mock/  Makefile  CI  .kiro/hooks
```
The two halves share only the tests and the documentation. The firmware does not call any simulation code, and no simulation is a substitute for a measurement.

## Major components
| Component | Folder | Purpose | Status |
|---|---|---|---|
| Firmware | `src/` | DS18B20 read, LCD and serial output, error handling | Implemented, host-tested |
| Mocks | `test/mock/` | Arduino library stand-ins for host builds | Implemented |
| Shared models | `test/simulations/*.h` | ADC and NTC, supply, battery, timer, sampling, RLC rail, thermal chain | Implemented |
| Simulations | `test/simulations/sim_*.cpp` | nine programs writing CSVs to `test/plots/` | Implemented |
| Plotting | `test/plotting-tools/` | `make_svg.py` (28 SVGs), `plots.gp` (never run) | Implemented, partly unverified |
| Assembly environment | `test/assembly/` | AVR programs (NTC lookup, dithered ADC reading, Timer1 tick, cycle checks, blink), C++ references, four simavr harnesses | Implemented |
| Unit tests | `test/unit/` | nine C++ programs, Python tests including documentation checks | Implemented |
| Tooling | `Makefile`, `pyproject.toml`, `uv.lock`, `.clang-*`, `.github/workflows/ci.yml` | one entry point, pinned tools, CI | Implemented |
| Kiro artefacts | `.kiro/` | steering, specs, hooks, scripts | Implemented, hooks not yet seen firing live |
| Documentation | `README.md` and three folder READMEs | explanation, diagrams, results, commands | Implemented |

## Main data flows
1. **Results:** a simulation (`sim_*.cpp`) writes `test/plots/*.csv`; `make_svg.py` turns them into `test/plots/*.svg`; `README.md` shows them. `make test-sims` compares reruns with the committed CSVs.
2. **Assembly:** `analog_models.h` (floating point) feeds `gen_ntc_table.cpp`, which writes the table used by both `ntc_fixed.h` and `ntc_lookup.S`; a simavr harness compares the two exactly.
3. **Checks:** a developer, a CI job or a Kiro hook calls `make`; targets run tests and linters over all of the above.

## The models of the environment (requirement 4)
These are not covered by another spec, so they are summarised here. All parameters are assumptions.

| Model | Method | Key numbers (modelled) |
|---|---|---|
| Static rail (`sim_supply`) | 5 V behind about 1 Ω; board 45 mA, LCD logic 1.5 mA, backlight 20 mA, DS18B20 1 mA converting, 4.7 kΩ pull-up | 46.50 mA and 4.9535 V idle; 66.50 mA and 4.9335 V with the backlight |
| Transient (`sim_transient_supply`) | series R, L = 10 µH, C with ESR, RK4 at 20 ns | ring period 73 µs, overshoot 15.5 % (5.78 V peak) at 10 µF; analytic and simulated values agree |
| Thermal (`sim_thermal`) | die, body and sheath heat capacities with thermal resistances to still air, RK4 | bare TO-92 time constant about 19 s, probe about 89 s; DS18B20 self-heating 0.75 °C bare |
| Coupled (`sim_coupled`) | rail droop feeds the ADC reference; thermal chain per sensor; 64-sample dithered ADC | with the backlight on, a TMP36 reads about +1.0 °C high from reference droop, an NTC divider shows none |

## Quality attributes
- **Honesty:** every result is labelled modelled or simulated; unrun commands are labelled (`.kiro/steering/product.md`).
- **Reproducibility:** fixed seeds, committed baselines, pinned tools, a clean-copy rehearsal of CI before each push.
- **Maintainability:** one definition per formula, tests next to every header, documentation checked by tests.
- **Portability:** Ubuntu only.

## Decisions
See `.kiro/steering/architecture-decisions.md` (ADR-1 to ADR-13).

## Constraints
See `.kiro/steering/hardware-constraints.md` for the Uno and ATmega328P limits (2 KB SRAM, 32-bit `millis()`, Timer0 reserved, shared I2C and ADC pins, 16 MHz ceramic resonator).

## Risks and unknowns
- The firmware has never been compiled by PlatformIO or run on hardware here, so the real build is unverified.
- Every model parameter is assumed. The conclusions are about shapes and orders of magnitude, not measured values.
- simavr's ADC differs from the model and from the datasheet formula; the ADC rounding model is unvalidated against a real chip.
- Hooks have not been seen firing live.
