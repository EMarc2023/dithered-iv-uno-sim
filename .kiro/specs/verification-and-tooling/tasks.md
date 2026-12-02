# Implementation Plan: Verification and tooling

> **Retrospective document.** Written on 2026-12-03. Checked tasks record work that already exists, with evidence (commit hashes are in `git log`). Unchecked tasks are open and not committed to.

## Completed

- [x] 1. Makefile entry points, unit tests, lint and format checks
  - Evidence: `Makefile`, `.clang-format`, `.clang-tidy`, `pyproject.toml`, `test/unit/`; commit `9922144`.
  - _Requirements: 1.1, 1.2, 1.3, 1.4, 2.1, 2.2_

- [x] 2. Shared model headers with their unit tests, and the simulation regression check
  - Evidence: `test/simulations/*.h`, `test/unit/test_analog_models.cpp`, `test_supply_battery.cpp`, `test_timer_model.cpp`, `test_sampling_model.cpp`, `test_models.cpp`, `Makefile` (`test-sims`); commit `36d517c`. All simulation output was byte-identical after the refactor.
  - _Requirements: 2.3, 3.1, 3.2, 3.3_

- [x] 3. Generated-file freshness checks
  - Evidence: `Makefile` (`test-tables`), `test/unit/test_make_svg.py`; commits `8fbab2a`, `92c6c59`.
  - _Requirements: 2.4, 4.1, 4.2_

- [x] 4. Documentation checks (links, file names, folder coverage, register tables, documented commands)
  - Evidence: `test/unit/test_docs.py`, `test/unit/test_make_svg.py` (README image links); commits `92c6c59`, `4da2b5a`. The checks found stale README references twice.
  - _Requirements: 5.1, 5.2, 5.3, 5.4_

- [x] 5. Pinned environment with `uv`, `make setup`, `make doctor`, prerequisites in the README
  - Evidence: `pyproject.toml`, `uv.lock`, `Makefile`, `README.md` ("Prerequisites"); commit `aa864bc`.
  - _Requirements: 6.1, 6.2, 6.3, 6.4_

- [x] 6. GitHub Actions workflow
  - Evidence: `.github/workflows/ci.yml`; commits `317b39d`, `aa864bc`, `8fbab2a`. The runs for the commits up to `4da2b5a` passed.
  - _Requirements: 7.1_

- [x] 7. Kiro steering files and retrospective specs
  - Evidence: `.kiro/steering/`, `.kiro/specs/`, `.kiro/README.md`. Written on 2026-12-03.
  - _Requirements: 8.1, 8.2_

- [x] 8. Kiro hooks and their scripts, tested directly, plus consistency checks for the `.kiro/` files
  - Evidence: `.kiro/hooks/`, `.kiro/scripts/run-checks.sh`, `.kiro/scripts/stop-gate.sh`, `.kiro/scripts/session-check.sh`, `.kiro/scripts/guard_generated_files.py`, `test/unit/test_kiro_artifacts.py`. The scripts were run with success, failure and malformed-input cases.
  - _Requirements: 4.3, 8.3, 8.5_

- [x] 9. Label what was not run
  - Evidence: `README.md` (`pio run`, `avrdude`), `test/plotting-tools/README.md` (`plots.gp`).
  - _Requirements: 10.2_

## Outstanding

- [ ] 10. Observe the hooks firing in a new Kiro session
  - Why open: hook files are read at session start, so none could fire in the session that created them.
  - Done when: in a fresh session, saving a matching file through the agent runs the hook, a failing check shows as a warning, `full-gate-on-stop` runs when code changed, and `guard-generated-files` blocks a write to `test/assembly/ntc_table.h`. Record what was seen, and adjust the matchers if the file-path form differs from the regular expressions.
  - _Requirements: 8.4_

- [ ] 11. Automate the deliberate-break checks
  - Why open: about 27 breaks of the assembly harnesses, and others for the firmware and models, were applied by hand and are not recorded in a script.
  - Done when: a script applies each break to a copy, runs the matching check, requires a failure, and is wired to a make target.
  - _Requirements: 9.1, 9.2_

- [ ] 12. Build the firmware with PlatformIO in CI
  - Why open: CI never runs `pio run`, so a compile error that only the Arduino toolchain reports would not be caught. Depends on `.kiro/specs/temperature-measurement/tasks.md` task 5.
  - _Requirements: 7.2_

- [ ] 13. Run `plots.gp` under gnuplot and record the result
  - Why open: gnuplot is not installed, the script has never been run.
  - _Requirements: 10.1_
