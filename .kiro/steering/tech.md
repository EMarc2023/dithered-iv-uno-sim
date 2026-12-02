---
inclusion: always
---

# Technology

Versions below are what the repository pins or what was installed when this file was written (2026-12-03, Ubuntu). Tested only on Ubuntu.

## Languages and where they are used
| Language | Used for | Standard or version |
|---|---|---|
| C++ | Firmware (`src/`), host simulations, unit tests, simavr harnesses, table generator | C++17, `g++` 15.2.0 on the host. The firmware is built by the Arduino toolchain through PlatformIO |
| AVR assembly (GNU `as` syntax, `.S` files) | ATmega328P programs in `test/assembly/` | `avr-gcc` 14.3.0, the C preprocessor runs first |
| Python | Plot generator and tests | `requires-python >= 3.10` (`pyproject.toml`), standard library only for project code |
| Make | Every build, test and lint entry point | `Makefile` |
| YAML | CI | `.github/workflows/ci.yml` |

## Firmware stack
- Board and framework: `platformio.ini` has one environment, `[env:uno]`: platform `atmelavr`, board `uno`, framework `arduino`, monitor speed 9600.
- Libraries: `OneWire@^2.3.8`, `DallasTemperature@^3.11.0`, `LiquidCrystal_I2C@^1.1.4` (all declared in `platformio.ini`, downloaded by PlatformIO).
- Build and upload: `pio run -t upload`, `pio device monitor`. PlatformIO is not installed in the development environment, so these commands have not been run here.

## Host tooling
| Tool | Version | Role |
|---|---|---|
| `g++`, `make`, `python3` | 15.2.0, system, 3.14.4 | build and run everything on the host |
| `uv` | 0.12.0 | creates `.venv` from `pyproject.toml` and `uv.lock` (`make setup`) |
| `ruff` | 0.17.6 (pinned in `uv.lock`) | Python lint and format |
| `clang-format` | 23.1.5 (pinned) | C++ format |
| `clang-tidy` | 23.1.6 (pinned) | C++ static analysis |
| `cppcheck` | 2.19.0 | C++ static analysis, installed from apt, not from PyPI |
| `avr-gcc`, `binutils-avr`, `avr-libc` | 14.3.0 | assemble and link for the ATmega328P, disassemble, register names |
| `simavr`, `libsimavr-dev` | 1.6+dfsg-3build2 | the AVR simulator and its C library, used by the harnesses |
| `gnuplot` | optional, not installed | only for `test/plotting-tools/plots.gp`, which has never been run |
| `avrdude` | optional, not installed | uploading assembly to a real Uno, untested |

`make doctor` checks that the tools are present and prints the install command for any that are missing. The full install line is in `README.md` under "Prerequisites".

## Dependencies the project does not have
No Python packages at runtime (`dependencies = []`). No C++ test framework: `test/unit/check.h` is a one-header framework written for this project. No network access is needed after `make setup`.

## CI
GitHub Actions, `ubuntu-latest`, on pushes to `main` and on pull requests. It installs `cppcheck` and the AVR packages with apt, runs `make setup` and `make doctor`, then `make test`, `make lint`, `make format-check`. Read-only token (`permissions: contents: read`).

## Kiro
This workspace uses Kiro CLI 3.8.1. Hooks live in `.kiro/hooks/` and call scripts in `.kiro/scripts/`. See `.kiro/README.md`.
