# Kiro artefacts for dithered-iv-uno-sim

Project context, specs and automations for Kiro (CLI 3.8.1), prepared for the Kiroween 2026 hackathon.

## Provenance: read this first
**These files are retrospective, except the documentation spec and standards described below.** They were written on 2026-12-03, after the project was built, by reading the repository. The project itself was developed step by step in conversation with Kiro, not through Kiro's spec-driven workflow. The specs did not drive the code. Their checkboxes record what the repository already contains, with evidence, and what is still open. Nothing here describes functionality that does not exist: unbuilt features are marked **Planned**.

Status words used everywhere: **Implemented**, **Partially implemented**, **Planned**.

## What is here
```
.kiro/
  README.md                          this file
  steering/                          project context that Kiro loads into the conversation
    product.md                       always   purpose, feature status table, rules for what may be claimed
    tech.md                          always   languages, tools and pinned versions, CI
    structure.md                     always   folder layout, where new things go, generated files
    conventions.md                   always   C++, Python, assembly and writing conventions
    build-and-test.md                always   commands, timings, what "done" means, testing expectations
    hardware-constraints.md          fileMatch (src/**, test/assembly/**, platformio.ini)  Uno and ATmega328P limits
    architecture-decisions.md        auto     13 decisions with reasons and evidence
    documentation-standards.md       always   rules for README.md and all other documentation (audience, accuracy, IEEE references)
  specs/                             requirements.md, design.md, tasks.md for each area
    project-overview/                cross-cutting requirements, architecture, milestones, status board
    temperature-measurement/         the DS18B20 firmware
    analog-sensing/                  NTC thermistor, ADC dithering, calibration
    sampling-and-timing/             polling versus Timer1 tick, sleep and battery estimate
    avr-assembly-environment/        assembly programs, simavr harnesses, clock cycles
    verification-and-tooling/        make targets, tests, lint, CI, documentation checks, hooks
    project-documentation/           requirements, design and tasks for the documentation (see below)
  hooks/                             Kiro hooks (JSON, format v1)
  scripts/                           the commands the hooks run
```

## Steering
Workspace steering files are Markdown with YAML front matter. The documented inclusion modes are `always`, `fileMatch` (with `fileMatchPattern`), `manual` and `auto` (with `name` and `description`). CLI V3, which is what 3.8.1 is, supports all four. `product.md`, `tech.md` and `structure.md` are the foundational files. The `.kiro/steering/*.md` front matter here uses only those documented fields.

Verified live: shortly after `product.md`, `tech.md`, `structure.md`, `conventions.md` and `build-and-test.md` were created, the running CLI session began applying them as workspace rules. `hardware-constraints.md` (fileMatch) and `architecture-decisions.md` (auto) load only when their condition is met, and that was not observed.

## The documentation spec and standards (not retrospective)
`specs/project-documentation/` and `steering/documentation-standards.md` were written by the project author on 2026-12-03 as instructions for the documentation work (commit `c3cca7a`). The standards file was first placed in the spec folder. It was then moved to `steering/`, and front matter (`inclusion: always`) and a top-level heading were added so that Kiro loads it and the steering checks accept it. Unlike the other specs, these files were written before the work they describe, and Kiro followed them to restructure `README.md`. They use a free-form format (`REQ-01` to `REQ-12`, phased task lists) instead of the EARS criteria, status tags and numbered tasks of the other specs.

`test/unit/test_kiro_artifacts.py` lists this spec separately, in `AUTHORED_SPECS`. It checks that the spec has its three files and does not call itself retrospective. The EARS, status-tag, task-numbering and status-board checks apply only to the six retrospective specs.

## Specs
The six retrospective spec folders follow one format. Each folder in `specs/` has `requirements.md`, `design.md` and `tasks.md`, as the Kiro documentation describes.
- **Requirements** are user stories with numbered acceptance criteria in the documented EARS form, `WHEN <condition> THE SYSTEM SHALL <behavior>`. Each criterion also carries one status tag and its evidence (a file, a test name, or a command).
- **Design** has the architecture, components and interfaces, data flow, error handling, testing strategy and limitations.
- **Tasks** uses `- [x]` for work that exists and `- [ ]` for work that is open, with `_Requirements: 1.1, 2.3_` references back to the criteria. The Kiro CLI documentation does not describe the exact checkbox and reference syntax, so this follows the common Kiro spec convention and was not confirmed against the documentation. No `.config.kiro` file was created, because the documentation does not describe one.

## Hooks
Hook files are `.kiro/hooks/<id>.json`, created with Kiro's own hook tool, format `v1`. All hooks run a script from `.kiro/scripts/` in the project root.

| Hook | When | What it does |
|---|---|---|
| `guard-generated-files` | before a file-writing tool | blocks edits to the NTC table, simulation CSVs, plot SVGs and `uv.lock`, and names the command that regenerates them |
| `session-toolchain-check` | session start | reports tools that `make doctor` finds missing; silent when none are |
| `check-firmware-and-unit-tests-on-save` | after saving C++ in `src/`, `test/unit/`, `test/mock/` | `make test-cpp format-check` |
| `check-simulations-on-save` | after saving a file in `test/simulations/` | `make test-sims test-cpp` |
| `check-assembly-on-save` | after saving a file in `test/assembly/` | `make test-tables test-asm test-cpp` |
| `check-python-and-docs-on-save` | after saving `.py`, `.md`, `.toml`, `.json` | `make lint-py test-py` (includes the documentation and `.kiro` checks) |
| `full-gate-on-stop` | when the agent ends its turn, if code, build or CI files differ from the last commit | `make test lint format-check`; on failure the agent keeps working |

To turn a hook off, set `"enabled": false` on it in its JSON file, or delete the file. `/hooks` lists them in a session.

### What is and is not verified about the hooks
- **Verified:** every script was run with success, failure and malformed-input cases (`test/unit/test_kiro_artifacts.py`). The hook files are checked for the documented format, valid triggers, matchers that compile and match the intended paths and not others, and commands that call existing scripts and `make` targets. The `make` targets were timed.
- **Not verified:** that Kiro fires them. The hook tool says hooks become active on the next session start, so none could fire in the session that created them. Start a new session and see `.kiro/specs/verification-and-tooling/tasks.md` task 10 for what to check.
- **Documented limits to expect:** file hooks fire only on changes the agent makes, not on manual editor saves. The stdin of `PostFileSave` is not documented, so no script reads it; the matchers are tested against both relative and absolute paths. Failures go to stderr, which Kiro shows as a warning.

## Checking these files
`make test-py` runs `test/unit/test_kiro_artifacts.py` (structure and consistency) and `test/unit/test_docs.py` (every link and file name in these Markdown files exists). Both also run in CI.
