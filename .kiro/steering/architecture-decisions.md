---
inclusion: auto
name: architecture-decisions
description: Architectural decisions of the dithered-iv-uno-sim project and the reasons for them. Use when changing how firmware, simulations, shared models, generated files, the simavr harnesses or the build tooling are organised, or when asked why something is built the way it is.
---

# Architectural decisions

Each entry gives the decision, why, what it costs, and where the evidence is (a file, or a commit shown by `git log`). These decisions were recorded after the fact, from the repository history. They were not written as decision records at the time.

## ADR-1: Two separate sensor paths
- **Decision:** the build uses a DS18B20 (digital, 12-bit ADC inside the sensor). The NTC thermistor path is a simulation and an assembly exercise, never part of the firmware.
- **Why:** the Uno's ADC is idle in the real build, so the ADC and dither results do not describe its readings. Mixing them would mislead.
- **Cost:** the analog work cannot be demonstrated on the real device without new wiring and firmware.
- **Evidence:** "Two separate sensor paths" in `README.md`; commit `377968c`.

## ADR-2: Pure firmware logic lives in a header-only file
- **Decision:** `src/temperature.h` holds the error check, °C to °F, and LCD line formatting. `src/main.cpp` only calls it.
- **Why:** the logic builds and tests on the host without the Arduino toolchain. Header-only keeps the one-line `g++` build working.
- **Cost:** the sketch itself is still tested only through mocks (`test/mock/`).
- **Evidence:** `src/temperature.h`, `test/unit/test_temperature.cpp`, `test/unit/test_firmware.cpp`; commit `9922144`. The simulation output was identical before and after.

## ADR-3: One definition per model, shared as headers
- **Decision:** formulas used by more than one simulation or test live in headers in `test/simulations/`, each in its own namespace. The `sim_*.cpp` files keep `main()` for printing and CSV output.
- **Why:** the same ADC, NTC and supply formulas had been written in several files and could drift apart.
- **Cost:** a model change changes several simulations at once.
- **Evidence:** `test/simulations/*.h`; commit `36d517c` (all simulation stdout and CSVs were byte-identical after the refactor).

## ADR-4: Committed results are the regression baseline
- **Decision:** `make test-sims` reruns every simulation in a scratch folder and requires its CSVs to equal `test/plots/*.csv` byte for byte. Runs use fixed seeds.
- **Why:** a refactor or a model edit that silently changes a published number gets caught.
- **Cost:** an intended change needs regenerated and committed CSVs and figures.
- **Evidence:** `Makefile` target `test-sims`, `test/plots/`.

## ADR-5: The NTC lookup table is generated from the C++ model
- **Decision:** `test/assembly/gen_ntc_table.cpp` writes `ntc_table.inc` (for the assembler) and `ntc_table.h` (for C++) from `analog_models.h`. `make test-tables` fails if the committed copies are stale.
- **Why:** the assembly then follows the same NTC model as every simulation, and a table cannot be hand-edited out of sync.
- **Cost:** two generated files are committed. The generator refuses a table that does not rise with the code, because the assembly relies on that.
- **Evidence:** `test/assembly/gen_ntc_table.cpp`, `.kiro/scripts/guard_generated_files.py`.

## ADR-6: Every assembly routine has a bit-exact C++ reference
- **Decision:** `ntc_fixed.h` and `adc_oversample_ref.h` implement the same integer algorithm as the assembly. The harness requires an exact match, then compares the reference with the floating-point model separately.
- **Why:** two independent implementations catch mistakes in either. The accuracy of the algorithm is judged against the model, not against the assembly.
- **Evidence:** `test/assembly/ntc_harness.cpp`, `adc_harness.cpp`, `test/unit/test_ntc_fixed.cpp`, `test_adc_oversample_ref.cpp`; commits `8fbab2a`, `52253cc`.

## ADR-7: simavr is the simulator, and its ADC arithmetic is bypassed
- **Decision:** the ADC harness works out the code with the project's model and feeds simavr the millivolt value that makes it return exactly that code.
- **Why:** simavr takes whole millivolts and converts with `mV * 1023 / vref`, truncated, which matches neither the datasheet formula (1024) nor the project's rounding model. simavr therefore cannot validate the ADC rounding model, and the README says so.
- **Cost:** ADC quantization is validated only in the C++ model.
- **Evidence:** `test/assembly/adc_harness.cpp` (header comment), `test/assembly/README.md` ("Limits to know about").

## ADR-8: Test programs stop on an address, not on `BREAK`
- **Decision:** each test stub sits at flash address 0, calls the routine, then spins at a known address. The harness steps the core until the program counter reaches that address.
- **Why:** `BREAK` does nothing without a debugger attached (checked on 2026-12-03: a program ran straight through a `break` instruction), so it cannot stop a run.
- **Correction:** the decision was first made on the belief that ELF symbols might not be available. That was not checked then. It was checked on 2026-12-03: the installed libsimavr does read symbols (25 from a small test program), so the harnesses could look the stop address up by name. The fixed layout still works and was kept.
- **Cost:** link order matters (the stub first). The harness checks the stub's bytes and stops if the layout is wrong.
- **Evidence:** `test/assembly/ntc_test_stub.S`, `adc_test_stub.S`, the layout check in each harness.

## ADR-9: Pin markers use `out PINx`, not `sbi PINx`
- **Decision:** `timer_tick.S` toggles its marker pins with `ldi r16, mask` then `out PINB, r16`.
- **Why:** in simavr, `sbi PINB, 5` also toggled PB4 while it was high, which the datasheet says should not happen. `out` writes exactly the bit wanted on both the simulator and the chip.
- **Evidence:** `test/assembly/timer_tick.S` comments; found while debugging the tick harness (commit `fa3b636`).

## ADR-10: Python dev tools through `pyproject.toml` and `uv`, cppcheck through apt
- **Decision:** ruff, clang-format and clang-tidy are pinned in `uv.lock`. cppcheck comes from the Ubuntu package archive.
- **Why:** unpinned `>=` ranges let CI change under a commit. The cppcheck wheel on PyPI is a repackaging by an individual, not the cppcheck project, so CI does not use it.
- **Evidence:** `pyproject.toml`, `uv.lock`, `.github/workflows/ci.yml`; commit `aa864bc`.

## ADR-11: `test/plots/` is the shared output folder
- **Decision:** simulations write CSVs to `test/plots/` (the path ../plots/ from `test/simulations/`), plotting tools read them and write figures there. `make_svg.py` finds the folder from its own path.
- **Why:** both sides use the same files, and README image links stay valid. Simulations must be run from `test/simulations/`.
- **Evidence:** commit `92c6c59`; `test/unit/test_make_svg.py`.

## ADR-12: Documentation claims are tested where they can be
- **Decision:** `test/unit/test_docs.py` checks Markdown links, backticked file names, the register tables against the `avr-gcc` header, and the documented `blink.S` commands and size. `test/unit/test_kiro_artifacts.py` checks the `.kiro/` files.
- **Why:** stale references were found in the README twice by this kind of check.
- **Cost:** a new documented number needs a check or an explicit "not verified".

## ADR-13: Kiro hooks call scripts, and scripts are tested directly
- **Decision:** hooks in `.kiro/hooks/` only call `.kiro/scripts/*`. The scripts print failures to stderr and exit non-zero, and are exercised by `test/unit/test_kiro_artifacts.py`.
- **Why:** hooks fire only in a new session and only on the agent's own edits, so the logic must be testable without triggering them.
- **Cost:** a live trigger has not been observed in the session that created the hooks. See `.kiro/README.md`.

## Not decided yet
- Whether the firmware should adopt a Timer1 tick and sleep (`.kiro/specs/sampling-and-timing/tasks.md`).
- Whether the NTC path should ever become real firmware (`.kiro/specs/analog-sensing/tasks.md`).
