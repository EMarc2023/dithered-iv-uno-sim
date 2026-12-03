"""Checks for the .kiro/ artefacts: steering files, specs, hooks and the scripts the hooks run. Standard library only.

What these tests can show: the files follow the documented formats, the specs are internally consistent and cite
evidence that exists, the hook matchers select the intended paths, and each script behaves as the hooks expect when run
directly. What they cannot show: that Kiro itself fires a hook. That needs a new Kiro session (see .kiro/README.md).
"""

import json
import os
import re
import shutil
import stat
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
KIRO = REPO / ".kiro"
SCRIPTS = KIRO / "scripts"

# Documented in the Kiro CLI hook tool and documentation (version 3.8.1).
HOOK_TRIGGERS = {
    "PreToolUse",
    "PermissionRequest",
    "PostToolUse",
    "SessionStart",
    "Stop",
    "SubagentStop",
    "UserPromptSubmit",
    "PreTaskExec",
    "PostTaskExec",
    "PreCompact",
    "PostCompact",
    "PostFileCreate",
    "PostFileSave",
    "PostFileDelete",
}
INCLUSION_MODES = {"always", "fileMatch", "manual", "auto"}
STATUS_TAGS = ("**[Implemented]**", "**[Partially implemented]**", "**[Planned]**")
SPECS = [
    "project-overview",
    "temperature-measurement",
    "analog-sensing",
    "sampling-and-timing",
    "avr-assembly-environment",
    "verification-and-tooling",
]
# Specs written by the author before the work they describe, in a free-form format (REQ-01 ..., phased task lists).
# They must have the three files, but the retrospective-format checks below (EARS criteria, status tags, numbered
# tasks, status board) apply only to SPECS. See .kiro/README.md ("The documentation spec and standards").
AUTHORED_SPECS = ["project-documentation"]


def read(path):
    return Path(path).read_text()


def tracked_text():
    """Text of the project's code and build files (not .kiro, not generated data): where evidence names must appear."""
    chunks = []
    for root, dirs, files in os.walk(REPO):
        dirs[:] = [
            d for d in dirs if d not in {".git", ".venv", "build", ".ruff_cache", "__pycache__", ".kiro", "plots"}
        ]
        for name in files:
            if name.endswith((".cpp", ".h", ".S", ".inc", ".py", ".sh", ".yml", ".toml", ".md")) or name == "Makefile":
                chunks.append(read(Path(root) / name))
    return "\n".join(chunks)


# ---------------------------------------------------------------- steering
def parse_front_matter(path):
    text = read(path)
    if not text.startswith("---\n"):
        return None, text
    end = text.index("\n---\n", 4)
    fields = {}
    for line in text[4:end].splitlines():
        key, _, value = line.partition(":")
        value = value.strip()
        fields[key.strip()] = json.loads(value) if value.startswith("[") else value
    return fields, text[end + 5 :]


def glob_to_regex(pattern):
    out, i = "", 0
    while i < len(pattern):
        if pattern.startswith("**", i):
            out += ".*"
            i += 2
        elif pattern[i] == "*":
            out += "[^/]*"
            i += 1
        else:
            out += re.escape(pattern[i])
            i += 1
    return re.compile("^" + out + "$")


class TestSteering(unittest.TestCase):
    def files(self):
        return sorted((KIRO / "steering").glob("*.md"))

    def test_foundation_files_exist_and_are_always_included(self):
        for name in ("product.md", "tech.md", "structure.md"):
            fields, _ = parse_front_matter(KIRO / "steering" / name)
            self.assertIsNotNone(fields, f"{name} has no front matter")
            self.assertEqual(fields.get("inclusion"), "always", name)

    def test_front_matter_uses_only_documented_fields_and_values(self):
        for path in self.files():
            fields, body = parse_front_matter(path)
            self.assertIsNotNone(fields, f"{path.name}: front matter must be the first content of the file")
            self.assertIn(fields.get("inclusion"), INCLUSION_MODES, path.name)
            allowed = {"inclusion", "fileMatchPattern", "name", "description"}
            self.assertLessEqual(set(fields), allowed, f"{path.name}: unexpected front matter keys")
            if fields["inclusion"] == "fileMatch":
                self.assertIn("fileMatchPattern", fields, path.name)
            if fields["inclusion"] == "auto":
                self.assertTrue(
                    fields.get("name") and fields.get("description"), f"{path.name}: auto needs name and description"
                )
            self.assertTrue(body.strip().startswith("# "), f"{path.name}: body should start with a heading")

    def test_file_match_patterns_match_real_files(self):
        everything = [
            str(p.relative_to(REPO)).replace(os.sep, "/")
            for p in REPO.rglob("*")
            if p.is_file() and ".git/" not in str(p) and ".venv" not in p.parts and "build" not in p.parts
        ]
        for path in self.files():
            fields, _ = parse_front_matter(path)
            if fields["inclusion"] != "fileMatch":
                continue
            patterns = fields["fileMatchPattern"]
            patterns = [patterns] if isinstance(patterns, str) else patterns
            for pattern in patterns:
                regex = glob_to_regex(pattern)
                self.assertTrue(any(regex.match(f) for f in everything), f"{path.name}: {pattern} matches no file")

    def test_steering_states_the_retrospective_provenance(self):
        self.assertIn("retrospective", read(KIRO / "steering" / "product.md").lower())

    def test_every_feature_status_uses_the_three_status_words(self):
        text = read(KIRO / "steering" / "product.md")
        table = text[text.index("## Feature status") : text.index("## Rules for anything")]
        rows = [
            r for r in table.splitlines() if r.startswith("| ") and not r.startswith("| Feature") and "---" not in r
        ]
        self.assertGreaterEqual(len(rows), 8)
        for row in rows:
            status = row.split("|")[2]
            self.assertRegex(status, r"Implemented|Partially implemented|Planned", row)


# ---------------------------------------------------------------- specs
def parse_requirements(path):
    """Return {requirement number: title} and a list of (id, text) for the acceptance criteria."""
    text = read(path)
    requirements = dict(re.findall(r"^### Requirement (\d+): (.+)$", text, re.MULTILINE))
    criteria = [(m.group(1), m.group(0)) for m in re.finditer(r"^(\d+\.\d+) .+$", text, re.MULTILINE)]
    return requirements, criteria


def parse_tasks(path):
    """Return a list of (checked, number, block text, referenced criterion ids)."""
    text = read(path)
    tasks = []
    for m in re.finditer(r"^- \[([ x])\] (\d+)\. .+?(?=^- \[|^## |\Z)", text, re.MULTILINE | re.DOTALL):
        block = m.group(0)
        refs = re.search(r"_Requirements: ([^_]+)_", block)
        ids = [r.strip() for r in refs.group(1).split(",")] if refs else []
        tasks.append((m.group(1) == "x", int(m.group(2)), block, ids))
    return tasks


class TestSpecs(unittest.TestCase):
    def test_every_spec_has_the_three_files(self):
        present = sorted(p.name for p in (KIRO / "specs").iterdir() if p.is_dir())
        self.assertEqual(present, sorted(SPECS + AUTHORED_SPECS))
        for spec in SPECS + AUTHORED_SPECS:
            for name in ("requirements.md", "design.md", "tasks.md"):
                self.assertTrue((KIRO / "specs" / spec / name).is_file(), f"{spec}/{name}")

    def test_authored_specs_do_not_claim_to_be_retrospective(self):
        # The retrospective label would be false for a spec written before its work.
        for spec in AUTHORED_SPECS:
            for name in ("requirements.md", "design.md", "tasks.md"):
                self.assertNotIn("Retrospective document", read(KIRO / "specs" / spec / name), f"{spec}/{name}")

    def test_every_spec_file_says_it_is_retrospective(self):
        for spec in SPECS:
            for name in ("requirements.md", "design.md", "tasks.md"):
                head = "\n".join(read(KIRO / "specs" / spec / name).splitlines()[:4])
                self.assertIn("Retrospective document", head, f"{spec}/{name}")

    def test_requirements_follow_the_documented_structure(self):
        for spec in SPECS:
            path = KIRO / "specs" / spec / "requirements.md"
            text = read(path)
            requirements, criteria = parse_requirements(path)
            self.assertGreaterEqual(len(requirements), 1, spec)
            self.assertEqual(text.count("**User Story:**"), len(requirements), f"{spec}: a user story per requirement")
            self.assertEqual(text.count("#### Acceptance Criteria"), len(requirements), spec)
            self.assertIn("## Introduction", text, spec)
            # criterion numbers are N.1, N.2, ... in order inside requirement N
            seen = {}
            for cid, _ in criteria:
                number, index = cid.split(".")
                self.assertIn(number, requirements, f"{spec}: criterion {cid} has no requirement {number}")
                seen.setdefault(number, []).append(int(index))
            for number, indexes in seen.items():
                self.assertEqual(indexes, list(range(1, len(indexes) + 1)), f"{spec}: requirement {number}")
            for number in requirements:
                self.assertIn(number, seen, f"{spec}: requirement {number} has no criteria")

    def test_every_criterion_is_ears_form_with_exactly_one_status_and_the_right_support(self):
        gap = re.compile(r"\bNot\b|\bnot\b|\bNo\b|\bno\b|Candidates only")
        for spec in SPECS:
            _, criteria = parse_requirements(KIRO / "specs" / spec / "requirements.md")
            for cid, text in criteria:
                where = f"{spec} {cid}"
                self.assertIn("THE SYSTEM SHALL", text, where)
                self.assertRegex(text, r"\b(WHEN|WHILE|WHERE|IF)\b|^\d+\.\d+ THE SYSTEM SHALL", where)
                tags = [t for t in STATUS_TAGS if t in text]
                self.assertEqual(len(tags), 1, f"{where}: needs exactly one status tag, has {tags}")
                if tags[0] == "**[Implemented]**":
                    self.assertIn("Evidence:", text, f"{where}: an implemented criterion needs evidence")
                else:
                    self.assertRegex(text, gap, f"{where}: say what is missing")

    def test_design_files_have_the_expected_sections(self):
        for spec in SPECS:
            text = read(KIRO / "specs" / spec / "design.md")
            self.assertRegex(text, r"## (Overview|System context)", spec)
            self.assertRegex(text, r"## (Limitations|Risks and unknowns)", spec)

    def test_tasks_are_numbered_evidenced_and_traced_to_requirements(self):
        for spec in SPECS:
            req_path = KIRO / "specs" / spec / "requirements.md"
            _, criteria = parse_requirements(req_path)
            ids = {cid for cid, _ in criteria}
            tasks = parse_tasks(KIRO / "specs" / spec / "tasks.md")
            self.assertGreaterEqual(len(tasks), 1, spec)
            self.assertEqual([t[1] for t in tasks], list(range(1, len(tasks) + 1)), f"{spec}: task numbers")
            for checked, number, block, refs in tasks:
                self.assertTrue(refs, f"{spec} task {number}: no _Requirements: line")
                for ref in refs:
                    self.assertIn(ref, ids, f"{spec} task {number}: unknown criterion {ref}")
                marker = "Evidence:" if checked else "Why open:"
                self.assertIn(marker, block, f"{spec} task {number}: needs '{marker}'")

    def test_every_criterion_is_covered_by_the_right_kind_of_task(self):
        for spec in SPECS:
            _, criteria = parse_requirements(KIRO / "specs" / spec / "requirements.md")
            tasks = parse_tasks(KIRO / "specs" / spec / "tasks.md")
            done = {r for checked, _, _, refs in tasks if checked for r in refs}
            open_ = {r for checked, _, _, refs in tasks if not checked for r in refs}
            for cid, text in criteria:
                if "**[Implemented]**" in text:
                    self.assertIn(cid, done, f"{spec} {cid}: implemented but no completed task covers it")
                else:
                    self.assertIn(cid, open_, f"{spec} {cid}: not implemented but no outstanding task covers it")

    def test_status_board_matches_the_specs(self):
        text = read(KIRO / "specs" / "project-overview" / "tasks.md")
        board = text[text.index("## Status board") :]
        for spec in SPECS[1:]:
            row = re.search(rf"^\| `{spec}` \| (\d+) \| (\d+) \|", board, re.MULTILINE)
            self.assertIsNotNone(row, f"status board has no row for {spec}")
            requirements, _ = parse_requirements(KIRO / "specs" / spec / "requirements.md")
            open_tasks = [t for t in parse_tasks(KIRO / "specs" / spec / "tasks.md") if not t[0]]
            self.assertEqual(int(row.group(1)), len(requirements), f"{spec}: requirement count")
            self.assertEqual(int(row.group(2)), len(open_tasks), f"{spec}: open task count")

    def test_named_tests_in_the_specs_exist_in_the_code(self):
        code = tracked_text()
        stems = {p.stem for p in REPO.rglob("*") if p.is_file() and ".git" not in p.parts}
        name = re.compile(r"^[a-z][a-z0-9]*(_[a-z0-9]+){2,}$")
        problems = []
        for md in sorted((KIRO).rglob("*.md")):
            for token in re.findall(r"`([^`\n]+)`", read(md)):
                if name.match(token) and token not in code and token not in stems:
                    problems.append(f"{md.relative_to(REPO)}: `{token}`")
        self.assertEqual(problems, [], "test or identifier names that appear nowhere in the code")


# ---------------------------------------------------------------- hooks
def make_targets():
    text = read(REPO / "Makefile")
    targets = set()
    for line in text.splitlines():
        if line.startswith(".PHONY:"):
            targets |= set(line.split(":", 1)[1].split())
        m = re.match(r"^([A-Za-z0-9_-]+):", line)
        if m:
            targets.add(m.group(1))
    return targets


def load_hooks():
    hooks = []
    for path in sorted((KIRO / "hooks").glob("*.json")):
        data = json.loads(read(path))
        for hook in data["hooks"]:
            hooks.append((path, data, hook))
    return hooks


# paths that must and must not trigger each save hook, as a relative path and an absolute path
MATCH_EXPECTATIONS = {
    "check-firmware-and-unit-tests-on-save": (
        ["src/main.cpp", "src/temperature.h", "test/unit/test_firmware.cpp", "test/mock/Arduino.h"],
        ["README.md", "test/simulations/analog_models.h", "test/assembly/ntc_lookup.S", "src/notes.txt"],
    ),
    "check-simulations-on-save": (
        ["test/simulations/sim_analog.cpp", "test/simulations/analog_models.h"],
        ["test/unit/test_models.cpp", "test/plots/analog.csv", "test/simulations/README.md"],
    ),
    "check-assembly-on-save": (
        [
            "test/assembly/ntc_lookup.S",
            "test/assembly/ntc_table.inc",
            "test/assembly/ntc_harness.cpp",
            "test/assembly/ntc_fixed.h",
        ],
        ["test/assembly/README.md", "test/simulations/sim_dither.cpp", "src/main.cpp"],
    ),
    "check-python-and-docs-on-save": (
        [
            "test/unit/test_docs.py",
            "README.md",
            "pyproject.toml",
            ".kiro/hooks/full-gate-on-stop.json",
            ".kiro/steering/tech.md",
        ],
        ["src/main.cpp", "test/assembly/ntc_lookup.S", "Makefile"],
    ),
}


class TestHooks(unittest.TestCase):
    def test_hook_files_use_the_documented_format(self):
        self.assertGreaterEqual(len(load_hooks()), 7)
        names = set()
        for path, data, hook in load_hooks():
            where = path.name
            self.assertEqual(data["version"], "v1", where)
            self.assertTrue(hook["name"] and hook["description"], where)
            self.assertNotIn(hook["name"], names, where)
            names.add(hook["name"])
            self.assertIn(hook["trigger"], HOOK_TRIGGERS, where)
            self.assertIn(hook["action"]["type"], ("command", "agent"), where)
            if hook["action"]["type"] == "command":
                self.assertTrue(hook["action"]["command"], where)
                timeout = hook["action"].get("timeout", hook.get("timeout"))
                self.assertTrue(isinstance(timeout, (int, float)) and timeout > 0, f"{where}: set a timeout")
            if "matcher" in hook:
                re.compile(hook["matcher"])

    def test_hooks_call_scripts_that_exist_and_make_targets_that_exist(self):
        targets = make_targets()
        for path, _, hook in load_hooks():
            command = hook["action"]["command"]
            self.assertNotIn(str(REPO), command, f"{path.name}: no absolute paths")
            script = re.search(r"\.kiro/scripts/[\w.-]+", command)
            self.assertIsNotNone(script, f"{path.name}: should call a script in .kiro/scripts")
            script_path = REPO / script.group(0)
            self.assertTrue(script_path.is_file(), f"{path.name}: {script.group(0)} missing")
            self.assertTrue(script_path.stat().st_mode & stat.S_IXUSR, f"{script.group(0)} is not executable")
            if script.group(0).endswith("run-checks.sh"):
                for target in command.split("run-checks.sh", 1)[1].split():
                    self.assertIn(target, targets, f"{path.name}: make target {target} does not exist")

    def test_file_save_matchers_select_the_intended_paths_only(self):
        by_id = {path.stem: hook for path, _, hook in load_hooks()}
        for hook_id, (must, must_not) in MATCH_EXPECTATIONS.items():
            matcher = re.compile(by_id[hook_id]["matcher"])
            for rel in must:
                for candidate in (rel, f"{REPO}/{rel}"):
                    self.assertTrue(matcher.search(candidate), f"{hook_id} should match {candidate}")
            for rel in must_not:
                for candidate in (rel, f"{REPO}/{rel}"):
                    self.assertFalse(matcher.search(candidate), f"{hook_id} should not match {candidate}")

    def test_the_stop_and_session_hooks_have_no_matcher(self):
        by_id = {path.stem: hook for path, _, hook in load_hooks()}
        self.assertNotIn("matcher", by_id["full-gate-on-stop"])
        self.assertEqual(by_id["full-gate-on-stop"]["trigger"], "Stop")
        self.assertEqual(by_id["session-toolchain-check"]["trigger"], "SessionStart")
        self.assertEqual(by_id["guard-generated-files"]["trigger"], "PreToolUse")

    def test_every_check_target_a_hook_runs_is_also_part_of_the_gate(self):
        # The save hooks run subsets of what the Stop hook runs through `make test lint format-check`.
        test_deps = re.search(r"^test: (.+)$", read(REPO / "Makefile"), re.MULTILINE).group(1).split()
        lint_deps = re.search(r"^lint: (.+)$", read(REPO / "Makefile"), re.MULTILINE).group(1).split()
        gate = set(test_deps) | set(lint_deps) | {"test", "lint", "format-check"}
        for path, _, hook in load_hooks():
            command = hook["action"]["command"]
            if "run-checks.sh" in command:
                for target in command.split("run-checks.sh", 1)[1].split():
                    self.assertIn(target, gate, f"{path.name}: {target} is not part of make test, lint or format-check")


# ---------------------------------------------------------------- scripts
def run(cmd, stdin=None, cwd=REPO, env=None):
    merged = {**os.environ, **(env or {})}
    return subprocess.run(cmd, input=stdin, capture_output=True, text=True, cwd=cwd, env=merged, check=False)


class TestGuardScript(unittest.TestCase):
    def guard(self, event):
        return run(["python3", str(SCRIPTS / "guard_generated_files.py")], stdin=json.dumps(event))

    def write_event(self, path, tool="fs_write", cwd=None):
        event = {"hook_event_name": "PreToolUse", "tool_name": tool, "tool_input": {"path": path}}
        if cwd:
            event["cwd"] = cwd
        return event

    def test_generated_files_are_blocked_with_the_regenerating_command(self):
        cases = {
            "test/assembly/ntc_table.h": "make tables",
            "test/assembly/ntc_table.inc": "make tables",
            "test/plots/analog.csv": "make test-sims",
            "test/plots/analog_voltage.svg": "make_svg.py",
            "uv.lock": "uv lock",
        }
        for path, hint in cases.items():
            for tool in ("fs_write", "str_replace"):
                result = self.guard(self.write_event(path, tool))
                self.assertEqual(result.returncode, 2, f"{tool} {path}")
                self.assertIn(hint, result.stderr)

    def test_absolute_and_dotted_paths_are_recognised(self):
        absolute = str(REPO / "test/assembly/ntc_table.h")
        self.assertEqual(self.guard(self.write_event(absolute, cwd=str(REPO))).returncode, 2)
        self.assertEqual(self.guard(self.write_event("./uv.lock")).returncode, 2)

    def test_normal_files_and_similar_names_are_allowed(self):
        for path in (
            "src/main.cpp",
            "test/assembly/ntc_lookup.S",
            "test/assembly/gen_ntc_table.cpp",
            "test/assembly/ntc_table_notes.md",
            "test/plots/README.md",
            "pyproject.toml",
        ):
            self.assertEqual(self.guard(self.write_event(path)).returncode, 0, path)

    def test_the_guard_fails_open(self):
        self.assertEqual(run(["python3", str(SCRIPTS / "guard_generated_files.py")], stdin="not json").returncode, 0)
        self.assertEqual(run(["python3", str(SCRIPTS / "guard_generated_files.py")], stdin="[]").returncode, 0)
        self.assertEqual(self.guard({"tool_name": "execute_bash", "tool_input": {"command": "ls"}}).returncode, 0)
        self.assertEqual(self.guard({"tool_name": "fs_write"}).returncode, 0)


class TestRunChecksScript(unittest.TestCase):
    def test_success_prints_one_line_and_exits_zero(self):
        result = run([str(SCRIPTS / "run-checks.sh"), "help"])
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout.strip(), "make help: ok")
        self.assertEqual(result.stderr, "")

    def test_failure_goes_to_stderr_and_exits_one(self):
        result = run([str(SCRIPTS / "run-checks.sh"), "no-such-target"])
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")
        self.assertIn("make no-such-target FAILED", result.stderr)
        self.assertIn("No rule to make target", result.stderr)

    def test_no_arguments_is_a_usage_error(self):
        result = run([str(SCRIPTS / "run-checks.sh")])
        self.assertEqual(result.returncode, 64)
        self.assertIn("usage", result.stderr)


@unittest.skipIf(shutil.which("git") is None or shutil.which("make") is None, "needs git and make")
class TestStopGateScript(unittest.TestCase):
    """Run the gate in a scratch git repository so the real repository is never touched."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        (self.dir / ".kiro" / "scripts").mkdir(parents=True)
        for name in ("stop-gate.sh", "run-checks.sh"):
            shutil.copy(SCRIPTS / name, self.dir / ".kiro" / "scripts" / name)
        (self.dir / "Makefile").write_text("ok:\n\t@echo fine\n")
        identity = {
            "GIT_AUTHOR_NAME": "t",
            "GIT_AUTHOR_EMAIL": "t@t",
            "GIT_COMMITTER_NAME": "t",
            "GIT_COMMITTER_EMAIL": "t@t",
        }
        self.env = {**identity}
        run(["git", "init", "-q", "."], cwd=self.dir)
        run(["git", "add", "-A"], cwd=self.dir, env=self.env)
        run(["git", "commit", "-qm", "base"], cwd=self.dir, env=self.env)

    def tearDown(self):
        self.tmp.cleanup()

    def gate(self, targets):
        return run([".kiro/scripts/stop-gate.sh"], cwd=self.dir, env={**self.env, "KIRO_GATE_TARGETS": targets})

    def test_clean_tree_does_nothing(self):
        result = self.gate("no-such-target")
        self.assertEqual(result.returncode, 0)

    def test_documentation_only_changes_do_nothing(self):
        (self.dir / "README.md").write_text("x\n")
        self.assertEqual(self.gate("no-such-target").returncode, 0)

    def test_a_changed_source_file_runs_the_checks_and_passes_when_they_pass(self):
        (self.dir / "src").mkdir()
        (self.dir / "src" / "a.cpp").write_text("int x;\n")
        result = self.gate("ok")
        self.assertEqual(result.returncode, 0)
        self.assertIn("make ok: ok", result.stdout)

    def test_a_changed_source_file_with_failing_checks_exits_one(self):
        (self.dir / "src").mkdir()
        (self.dir / "src" / "a.py").write_text("x = 1\n")
        result = self.gate("no-such-target")
        self.assertEqual(result.returncode, 1)
        self.assertIn("FAILED", result.stderr)

    def test_the_makefile_counts_as_a_build_file(self):
        (self.dir / "Makefile").write_text("ok:\n\t@echo changed\n")
        self.assertEqual(self.gate("no-such-target").returncode, 1)


class TestSessionCheckScript(unittest.TestCase):
    def test_it_never_fails_and_only_reports_missing_tools(self):
        result = run([str(SCRIPTS / "session-check.sh")])
        self.assertEqual(result.returncode, 0)
        for line in result.stdout.splitlines():
            self.assertTrue(line.startswith(("Toolchain check", "MISSING")), line)


if __name__ == "__main__":
    unittest.main()
