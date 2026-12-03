# Design Document: Verification and tooling

> **Retrospective document.** It describes the repository as it is on 2026-12-03.

## Overview
`Makefile` is the single entry point. Tests, lint, CI and the Kiro hooks all call it, so there is one definition of "checked".

```
 editor/agent --save--> Kiro hooks (.kiro/hooks) --> .kiro/scripts/run-checks.sh --> make <targets>
 developer ---------------------------------------------------------------------> make test | lint | format-check
 GitHub push/PR ----> .github/workflows/ci.yml -----------------------------------> make setup, doctor, test, lint, format-check
```

## Make targets
| Target | What it does |
|---|---|
| `setup` | `uv sync --locked`: `.venv` with pinned ruff, clang-format, clang-tidy |
| `doctor` | checks `g++`, `python3`, `make`, `cppcheck`, `avr-gcc`, `simavr`, the libsimavr headers, `uv`, `ruff`, `clang-format`, `clang-tidy`; prints the install command for each missing one |
| `test` | `test-cpp test-sims test-tables test-asm test-py` |
| `test-cpp` | builds each `test/unit/test_*.cpp` into `build/` and runs it |
| `test-sims` | builds each `sim_*.cpp` with `-O2`, runs all in `build/simrun/simulations`, compares `build/simrun/plots/*.csv` with `test/plots/*.csv` using `cmp` |
| `test-tables`, `tables` | regenerate the NTC table into `build/tables` and compare with the committed files / write the committed files |
| `test-asm` | assemble and run the four assembly harnesses (about 16 s) |
| `test-py` | `python3 -m unittest discover -s test/unit -p "test_*.py"` |
| `lint`, `lint-cpp`, `lint-py` | clang-tidy (two invocations: files that include the Arduino mocks, and the rest), cppcheck, ruff |
| `format`, `format-check` | clang-format and `ruff format` |

## Static analysis settings
- `.clang-tidy`: `bugprone-*`, `clang-analyzer-*`, `performance-*`, `misc-*`, a few `modernize-*` and `readability-*`, minus noisy checks (internal linkage, const correctness, throwing static initialisation, easily swappable parameters), warnings as errors. Header filter covers `src/`, `test/unit/` and the model headers.
- `cppcheck 2.19.0` with `--enable=warning,style,performance,portability --inline-suppr`, `useStlAlgorithm` suppressed, mock headers suppressed.
- `ruff` rules `E, F, W, I, B, UP, C4, SIM, RUF`, line length 120.

## Tests
| Area | Files | Count at time of writing (2026-12-03) |
|---|---|---|
| C++ unit tests | nine programs in `test/unit/` | 132 tests |
| Python tests | `test_make_svg.py`, `test_docs.py`, `test_kiro_artifacts.py` | 33 tests before the `.kiro` tests were added |
| Simulation regression | 9 simulations, 13 CSVs | `make test-sims` |
| Assembly | 4 harnesses | `make test-asm` |

The counts are a snapshot. `make test` prints the current numbers.

Documentation tests (`test_docs.py`): walk every `.md` file (skipping `.git`, `.venv`, `build`), check links and backticked file names against the file tree, check folder READMEs cover their folders, check the register tables against `avr-gcc -dM -E`, and run the documented `blink.S` commands in a temporary folder.

## CI
`.github/workflows/ci.yml`: checkout, `astral-sh/setup-uv`, apt install (`cppcheck`, `gcc-avr`, `binutils-avr`, `avr-libc`, `simavr`, `libsimavr-dev`), `make setup`, `make doctor`, `make test`, `make lint`, `make format-check`. One job, `ubuntu-latest`, `permissions: contents: read`. Rehearsed locally in a clean copy before each push.

## Kiro hooks and scripts
Hooks (`.kiro/hooks/*.json`, format v1, created with the hook tool of Kiro CLI 3.8.1) only call scripts in `.kiro/scripts/`.

| Hook | Trigger and matcher | Script and targets | Runs about |
|---|---|---|---|
| `guard-generated-files` | PreToolUse, tag `write` | `guard_generated_files.py`: exit 2 and a message for the generated files | instant |
| `session-toolchain-check` | SessionStart | `session-check.sh`: prints missing tools from `make doctor`, nothing if complete | 1 s |
| `check-firmware-and-unit-tests-on-save` | PostFileSave, `src/`, `test/unit/`, `test/mock/` C++ | `run-checks.sh test-cpp format-check` | under 2 s |
| `check-simulations-on-save` | PostFileSave, `test/simulations/` | `run-checks.sh test-sims test-cpp` | about 4 s |
| `check-assembly-on-save` | PostFileSave, `test/assembly/` `.S .inc .h .cpp` | `run-checks.sh test-tables test-asm test-cpp` | about 18 s |
| `check-python-and-docs-on-save` | PostFileSave, `.py .md .toml .json` | `run-checks.sh lint-py test-py` | under 2 s |
| `full-gate-on-stop` | Stop | `stop-gate.sh`: when code, build or CI files differ from HEAD, `make test lint format-check`; exit 1 makes the agent keep working | 1 to 2 minutes |

`run-checks.sh` prints one line on success, and on failure prints the last 60 lines of output to stderr and exits 1. `stop-gate.sh` ignores documentation-only changes. `KIRO_GATE_TARGETS` overrides its targets (the tests use this).

Limits, from the Kiro documentation: file hooks fire only on changes the agent makes; hook files are read at session start; the stdin of `PostFileSave` is undocumented, so no script reads it; stdout of a `PostFileSave` hook is not documented as reaching the agent, so failures go to stderr, which is documented to show as a warning.

## Error handling
- `run-checks.sh`: no arguments exits 64; a failing target exits 1 with the tail of the log; the log is always deleted.
- `guard_generated_files.py`: fails open (exit 0) on anything it cannot parse, and blocks (exit 2) only for the four generated-file patterns.
- `stop-gate.sh`: exit 0 when nothing relevant changed.

## Testing strategy for the `.kiro/` files
`test/unit/test_kiro_artifacts.py` checks structure and consistency and runs the scripts with synthetic input (see requirement 8.5). It cannot show that Kiro itself fires a hook. That needs a new session.

## Limitations
- Ubuntu only; PlatformIO and `avrdude` are not part of any check.
- Deliberate-break checks are manual.
- No code-coverage measurement exists.
