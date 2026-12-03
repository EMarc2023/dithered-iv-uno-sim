---
inclusion: always
---

# Build instructions and testing expectations

Run everything from the repository root. The `Makefile` is the single entry point and puts `.venv/bin` first on `PATH`.

## First-time setup (Ubuntu)
```
sudo apt install g++ make python3 cppcheck gcc-avr binutils-avr avr-libc simavr libsimavr-dev
make setup      # uv sync --locked: creates .venv with the pinned ruff, clang-format, clang-tidy
make doctor     # lists any missing tool with its install command
```
`uv` must already be installed (`curl -LsSf https://astral.sh/uv/install.sh | sh`).

## Commands
| Command | What it does | Time (incremental, this machine) |
|---|---|---|
| `make test` | Everything below that starts with `test-` | about 20 s; longer from a clean `build/` |
| `make test-cpp` | Builds and runs every C++ unit test in `test/unit/` | under 1 s |
| `make test-sims` | Reruns every `sim_*.cpp` in a scratch folder and requires its CSVs to equal `test/plots/*.csv` | about 3 s |
| `make test-tables` | Fails if `test/assembly/ntc_table.{h,inc}` differ from what the generator writes now | under 1 s |
| `make test-asm` | Assembles each AVR program and runs it on simavr against its C++ reference | about 16 s |
| `make test-py` | Python tests: plot generator, documentation links, register tables, `.kiro` artefacts | under 1 s |
| `make lint` | clang-tidy and cppcheck on C++, ruff on Python | about 26 s |
| `make format-check` / `make format` | Check or fix formatting | under 1 s |
| `make tables` | Regenerate the NTC table files | under 1 s |
| `make clean` | Remove `build/` | |

Firmware upload (`pio run -t upload`) is not part of `make`; PlatformIO is not installed in the development environment.

## What "done" means
A change is done when, locally and in a clean copy of the repository, all three of these pass:
```
make test
make lint
make format-check
```
CI (`.github/workflows/ci.yml`) runs the same three after `make setup` and `make doctor`. To rehearse CI, copy the tracked and new files to a scratch folder and run the sequence there (`make setup && make doctor && make test && make lint && make format-check`).

## Testing expectations
1. **New firmware behaviour** needs a test in `test/unit/test_firmware.cpp` (end to end against the mocks and a fake clock) or `test_temperature.cpp` (pure logic). Include the boundary and the failure case, not only the normal case.
2. **New shared model or formula** needs unit tests that pin known values, check monotonicity and range limits, and compare with an independent calculation.
3. **New simulation** is covered by the CSV comparison. Commit its CSV and figures.
4. **New assembly routine** needs: a C++ reference that is bit-exact, a harness that runs it on simavr for the whole input space or a stated sweep, a check of the calling convention (preserved registers, `r1 == 0`), and the cycle count. Then break the routine on purpose in several ways and confirm the harness reports each break (done by hand so far; see the open task in `.kiro/specs/verification-and-tooling/tasks.md`).
5. **Documentation** that states a number, an address or a command is covered by `test_docs.py` where possible. Add a check when you add such a claim.
6. **Tolerances** are derived (from theory or a measured run) and written next to the check. Do not loosen one to get a pass.
7. **Do not mark something verified** unless a command in this file ran and passed.

## Known limits of the checks
- The firmware is compiled and tested on the host against mocks. A host build uses a 64-bit `unsigned long` for `millis()`, so the 32-bit rollover after about 49.7 days is not exercised.
- simavr's ADC converts `mV * 1023 / vref` with truncation and takes whole millivolts, so it cannot validate the project's ADC rounding model. The harnesses inject ADC codes instead.
- simavr toggles other high pins on `sbi PINx`, and `BREAK` does nothing without a debugger. See `.kiro/steering/architecture-decisions.md`.
- Hooks in `.kiro/hooks/` fire only on changes the agent makes, not on manual editor saves.
