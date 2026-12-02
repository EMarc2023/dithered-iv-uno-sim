# Requirements Document: Verification and tooling

> **Retrospective document.** Written on 2026-12-03 from the existing `Makefile`, tests, CI configuration and `.kiro/` files. The tooling was built step by step in conversation, not from this spec. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, with evidence.

## Introduction
Everything in the project is checked by commands that anyone can run, and the same commands run in CI. This spec covers the build entry point, the unit and regression tests, static analysis and formatting, the documentation checks, the pinned development environment, the CI workflow, and the Kiro hooks that run these checks automatically.

## Glossary
- **Gate:** the three commands `make test`, `make lint`, `make format-check`.
- **Regression baseline:** the CSV files committed in `test/plots/`.
- **Hook:** a Kiro automation in `.kiro/hooks/` that runs a command on an event. Hooks fire only on changes the agent makes, not on manual editor saves.

## Requirements

### Requirement 1: One-command verification
**User Story:** As a developer, I want one command per kind of check, so that I always run the same checks as CI.

#### Acceptance Criteria
1.1 WHEN `make test` is run, THE SYSTEM SHALL build and run the C++ unit tests, rerun the simulations against the committed CSVs, check the generated table, run the AVR programs on simavr, and run the Python tests. **[Implemented]** Evidence: `Makefile` (target `test`).

1.2 WHEN `make lint` is run, THE SYSTEM SHALL run clang-tidy and cppcheck on the C++ code and ruff on the Python code, and fail on any finding. **[Implemented]** Evidence: `Makefile` (targets `lint-cpp`, `lint-py`), `.clang-tidy`, `pyproject.toml`.

1.3 WHEN `make format-check` is run, THE SYSTEM SHALL fail if any C++ or Python file needs reformatting, and `make format` SHALL fix it. **[Implemented]** Evidence: `Makefile`, `.clang-format`.

1.4 WHEN `make help` is run, THE SYSTEM SHALL list the targets. **[Implemented]** Evidence: `Makefile` (target `help`).

### Requirement 2: Unit tests
**User Story:** As a developer, I want fast tests for the firmware logic and every model, so that mistakes show up at once.

#### Acceptance Criteria
2.1 THE SYSTEM SHALL provide a dependency-free C++ test framework and one test program per topic, found by the name pattern `test_*.cpp`. **[Implemented]** Evidence: `test/unit/check.h`, `Makefile` (wildcard).

2.2 THE SYSTEM SHALL test the firmware's pure logic and the firmware itself against mocks with a fake clock. **[Implemented]** Evidence: `test/unit/test_temperature.cpp`, `test/unit/test_firmware.cpp`.

2.3 THE SYSTEM SHALL test every shared model header (analog, supply, battery, timer, sampling, RLC rail and thermal chain). **[Implemented]** Evidence: `test/unit/test_analog_models.cpp`, `test_supply_battery.cpp`, `test_timer_model.cpp`, `test_sampling_model.cpp`, `test_models.cpp`.

2.4 THE SYSTEM SHALL test the assembly references and the generated table. **[Implemented]** Evidence: `test/unit/test_ntc_fixed.cpp`, `test/unit/test_adc_oversample_ref.cpp`.

### Requirement 3: Regression of simulation output
**User Story:** As a developer, I want a change that alters a published number to fail loudly, so that results never change by accident.

#### Acceptance Criteria
3.1 WHEN `make test-sims` is run, THE SYSTEM SHALL rerun every `sim_*.cpp` in a scratch folder and fail if any CSV differs byte for byte from the committed one. **[Implemented]** Evidence: `Makefile` (target `test-sims`).

3.2 THE SYSTEM SHALL use fixed random seeds so that runs are reproducible. **[Implemented]** Evidence: `test/simulations/sim_dither.cpp`, `test/simulations/sampling_model.h`.

3.3 WHEN a simulation exits with a failed internal check, THE SYSTEM SHALL fail `make test-sims`. **[Implemented]** Evidence: `Makefile` (the loop stops on a non-zero exit), `test/simulations/sim_timer.cpp`.

### Requirement 4: Generated files cannot go stale
**User Story:** As a developer, I want generated files checked, so that no one edits them by hand or forgets to regenerate.

#### Acceptance Criteria
4.1 WHEN `make test-tables` is run, THE SYSTEM SHALL fail if the committed NTC table files differ from the generator's output. **[Implemented]** Evidence: `Makefile`, `test/assembly/gen_ntc_table.cpp`.

4.2 THE SYSTEM SHALL fail the Python tests if a committed SVG differs from what `make_svg.py` produces from the committed CSVs, or if a committed SVG is no longer produced. **[Implemented]** Evidence: `test/unit/test_make_svg.py`.

4.3 THE SYSTEM SHALL block the agent's file-writing tools on generated files and name the command that regenerates them. **[Implemented]** (script tested directly) Evidence: `.kiro/scripts/guard_generated_files.py`, `.kiro/hooks/guard-generated-files.json`, `test/unit/test_kiro_artifacts.py`. Whether Kiro invokes it live is open (requirement 8.4).

### Requirement 5: Documentation is checked
**User Story:** As a reader, I want the documentation to be true, so that I can rely on it.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL fail if any Markdown link points to a missing file, or any backticked file name in any `.md` file does not exist. **[Implemented]** Evidence: `test/unit/test_docs.py`.

5.2 THE SYSTEM SHALL fail if a source file in `test/simulations/`, `test/plotting-tools/` or `test/assembly/` is not mentioned in its folder's README, or a committed CSV or SVG is not listed in the READMEs. **[Implemented]** Evidence: `test/unit/test_docs.py`.

5.3 THE SYSTEM SHALL check every register address, width and bit position in `README.md` against the `avr-gcc` header, and run the documented assembly commands on `blink.S`. **[Implemented]** Evidence: `test/unit/test_docs.py`.

5.4 THE SYSTEM SHALL check that every README image link exists. **[Implemented]** Evidence: `test/unit/test_make_svg.py`.

### Requirement 6: Reproducible environment
**User Story:** As a new contributor, I want to set up the tools with two commands and be told what is missing.

#### Acceptance Criteria
6.1 THE SYSTEM SHALL pin ruff, clang-format and clang-tidy in `uv.lock` and create `.venv` with `make setup`. **[Implemented]** Evidence: `pyproject.toml`, `uv.lock`, `Makefile`.

6.2 WHEN `make doctor` is run, THE SYSTEM SHALL list each required tool as ok or MISSING with its install command. **[Implemented]** Evidence: `Makefile` (target `doctor`).

6.3 THE SYSTEM SHALL list the system packages and the one-time setup commands. **[Implemented]** Evidence: `README.md` ("Prerequisites"), `.kiro/steering/build-and-test.md`.

6.4 THE SYSTEM SHALL support Ubuntu. **[Implemented]** Evidence: `.github/workflows/ci.yml` (`ubuntu-latest`), `README.md` ("Prerequisites"). Tested only on Ubuntu; other systems are not tested and not claimed.

### Requirement 7: Continuous integration
**User Story:** As a maintainer, I want every push and pull request checked in a clean environment.

#### Acceptance Criteria
7.1 WHEN a commit is pushed to `main` or a pull request is opened, THE SYSTEM SHALL install the packages, run `make setup`, `make doctor`, `make test`, `make lint` and `make format-check` on `ubuntu-latest` with a read-only token. **[Implemented]** Evidence: `.github/workflows/ci.yml`. The latest run on `main` at the time of writing (commit `4da2b5a`) passed.

7.2 THE SYSTEM SHALL build the firmware with PlatformIO in CI. **[Planned]** Not implemented. CI does not run `pio run`.

### Requirement 8: Kiro artefacts and hooks
**User Story:** As a hackathon participant, I want the project's context, specs and automations in `.kiro/`, so that the agent works with the right facts and runs the right checks.

#### Acceptance Criteria
8.1 THE SYSTEM SHALL provide steering files for product context, technology, structure, conventions, build and test expectations, hardware constraints, and architectural decisions. **[Implemented]** Evidence: `.kiro/steering/product.md`, `tech.md`, `structure.md`, `conventions.md`, `build-and-test.md`, `hardware-constraints.md`, `architecture-decisions.md`.

8.2 THE SYSTEM SHALL provide retrospective specs (requirements, design, tasks) that separate implemented, partially implemented and planned work. **[Implemented]** Evidence: `.kiro/specs/`.

8.3 THE SYSTEM SHALL provide hooks that run the relevant checks after saves, a full gate when the agent finishes, a toolchain report at session start, and a guard for generated files, each calling a script that is tested directly. **[Implemented]** Evidence: `.kiro/hooks/*.json`, `.kiro/scripts/`, `test/unit/test_kiro_artifacts.py`.

8.4 WHEN a new Kiro session starts in this workspace and the agent saves a file matching a hook, THE SYSTEM SHALL run the matching hook. **[Planned]** Not observed. The hook tool reports that hooks become active on the next session start, so none could fire in the session that created them. The stdin shape of the file-save event is undocumented, so the scripts do not depend on it.

8.5 THE SYSTEM SHALL check the `.kiro/` files for structure and consistency (front matter, hook format and matchers, specs with three files, task and requirement cross-references, evidence that exists). **[Implemented]** Evidence: `test/unit/test_kiro_artifacts.py`.

### Requirement 9: Tests of the tests
**User Story:** As a maintainer, I want to know that a check can fail, so that a passing result means something.

#### Acceptance Criteria
9.1 THE SYSTEM SHALL have shown that tests and harnesses fail when the code under test is deliberately broken. **[Partially implemented]** Done by hand during development for the firmware logic, the C++ models, the doc tests and the four assembly harnesses. No script and no record of the individual breaks is in the repository.

9.2 THE SYSTEM SHALL run those deliberate breaks automatically. **[Planned]** Not implemented.

### Requirement 10: Optional extras that have not been verified
**User Story:** As a maintainer, I want to know which parts of the repository have never been run.

#### Acceptance Criteria
10.1 THE SYSTEM SHALL produce PNG plots with `test/plotting-tools/plots.gp` under gnuplot. **[Planned]** The script exists and has never been run, because gnuplot is not installed here.

10.2 THE SYSTEM SHALL state in the READMEs which commands were not run (`pio run`, `avrdude`, `gnuplot`). **[Implemented]** Evidence: `README.md`, `test/plotting-tools/README.md`.
