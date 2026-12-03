---
inclusion: always
---

# Coding and documentation conventions

These are the conventions the repository already follows, taken from its config files and code. The formatters enforce the layout rules, so run `make format` and do not argue with it.

## C++ (firmware, simulations, tests, harnesses)
- **Standard and style:** C++17. `.clang-format`: Google base style, 120 columns, 2-space indent, `PointerAlignment: Right`, includes not sorted. `make format-check` fails if a file is not formatted.
- **Static analysis:** `.clang-tidy` enables `bugprone-*`, `clang-analyzer-*`, `performance-*`, `misc-*` and a few `modernize` and `readability` checks, with warnings treated as errors. `cppcheck` runs with `--enable=warning,style,performance,portability`. Both must be clean. A suppression needs a comment saying why (see the `NOLINT` on the intentional `#include "../../src/main.cpp"`).
- **Names:** functions and variables in `camelCase` (`adcCode`, `ntcTemperature`), constants in `UPPER_SNAKE_CASE` (`VREF`, `R_FIXED`), types in `PascalCase` (`Dither`, `Lfsr`), namespaces in lowercase (`analog`, `supply`, `timer`, `battery`, `sampling`, `temperature`, `ntc_fixed`, `adc_ref`).
- **Shared models are header-only** in `test/simulations/` (`inline constexpr`, `inline` functions, a namespace per header). One definition, used by simulations and unit tests. Do not copy a formula into a second file.
- **Integer code:** use unsigned types for bit manipulation and shifts. `bugprone-signed-bitwise` flags signed operands, which is why the C++ references use division and modulo (`code / SPACING`, `code % SPACING`) where the assembly shifts and masks. Use `static_cast` for narrowing conversions. Mark locals `const`.
- **Floats:** no float loop counters (`bugprone-float-loop-counter`); use an integer index.
- **Determinism:** random numbers use a fixed seed (12345 for `std::mt19937`; `0xACE1` for the LFSR). A run must give the same numbers every time, because CSVs are compared byte for byte.
- **Tests:** `TEST(descriptive_snake_case_name) { CHECK(...); }` using `test/unit/check.h`. The name states the behaviour (`loop_reads_exactly_at_interval`). Each test program ends with `int main() { return runAllTests(); }`.

## Python
- Standard library only for project code. Dev tools come from `pyproject.toml`.
- `ruff` with rules `E, F, W, I, B, UP, C4, SIM, RUF`, line length 120, target Python 3.10. `make lint-py` and `make format-check` must pass.
- Tests are `unittest` classes in `test/unit/test_*.py`. Tests that write files do so in a temporary directory.

## AVR assembly (`.S`, GNU syntax)
- Start a file with `#define __SFR_OFFSET 0` and `#include <avr/io.h>`. Register names are then I/O addresses for `in`, `out`, `sbi`, `cbi`; memory-mapped registers (data address above 0x5F) use `lds` and `sts`.
- Follow the `avr-gcc` calling convention so a routine can be called from C: arguments in r25:r24, r23:r22, ...; result in r25:r24; r0, r18-r27, r30, r31 may be changed; r2-r17 and r28-r29 must be preserved; r1 must be zero on return (`clr r1` after any `mul`).
- Comment every non-obvious instruction with its cycle cost or its effect. A routine's header comment states inputs, outputs, registers used and what its test compares it with.
- Use `.equ` for constants, `lo8()` and `hi8()` for bytes, `.L` prefixes for local labels. Do not use `sbi PINx, n` to toggle a pin (simavr toggles other high pins too); use `ldi r16, mask` then `out PINx, r16`.
- Every assembly routine has a C++ reference and a simavr harness that requires an exact match. A routine without both is not finished.

## Generated files and committed results
- Never edit generated files by hand (list in `structure.md`). Change the source, regenerate, commit both.
- If a model or assumed value changes, the CSVs change. `make test-sims` then fails until the simulations are rerun, `make_svg.py` is rerun, and the new CSVs and SVGs are committed on purpose.

## Writing: comments, README, specs
- **Plain language.** Short sentences, one idea each, concrete numbers with units. No filler and no marketing words.
- **Label every result** as modelled, simulated, or measured. Give the assumption behind a modelled number. This is the most important rule in the project.
- **State what was verified and how**, or say it was not. Never write "should work" for something that was not run.
- **Cross-references must be true.** `test/unit/test_docs.py` checks every Markdown link and every backticked file name in every `.md` file, and the register tables against the `avr-gcc` header. A new file needs a mention in its folder's README.
- **Numbers that appear in prose** (cycle counts, error figures) come from a run. Do not round in a way that changes the claim.

## Commit messages
Imperative summary line, then a blank line and a few bullets saying what changed and what was verified (see `git log`). One logical change per commit. Run `make test lint format-check` first.

## Things to avoid
- Adding a new dependency (Python, C++ library) without a stated reason. The project has none at runtime.
- Reformatting files you are not changing.
- Weakening a test, tolerance or check to make it pass. Fix the cause, or explain the new bound in the same change.
