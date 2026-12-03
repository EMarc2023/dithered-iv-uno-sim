"""Check that cross-references in the Markdown documentation point at files that exist. Standard library only.

Two kinds of reference are checked in every .md file in the repository:
  1. Markdown links and images: [text](path) and ![alt](path).
  2. File names in backticks, such as `src/main.cpp`, `../plots/`, or `sim_analog.cpp`.
"""

import csv
import math
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SKIP_DIRS = {".git", ".venv", "build", ".ruff_cache", "__pycache__", ".pio", "node_modules"}
FILE_EXTENSIONS = (
    *("cpp", "h", "py", "gp", "csv", "svg", "png", "md", "ini", "toml", "yml", "lock", "txt", "S", "inc", "sh", "json"),
)

LINK = re.compile(r"!?\[[^\]]*\]\(([^)\s]+)\)")
BACKTICK = re.compile(r"`([^`\n]+)`")
PATHLIKE = re.compile(r"^[\w./-]+$")


def walk_repo():
    for root, dirs, files in os.walk(REPO):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for name in files:
            yield Path(root) / name


ALL_FILES = list(walk_repo())
BASENAMES = {p.name for p in ALL_FILES}
MARKDOWN = sorted(p for p in ALL_FILES if p.suffix == ".md")


def ignored_by_git():
    """Folder names in .gitignore (build/, .venv/, ...). They exist only after a build, so naming them is fine."""
    path = REPO / ".gitignore"
    if not path.exists():
        return set()
    names = set()
    for line in path.read_text().splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            names.add(line.strip("/"))
    return names


GIT_IGNORED = ignored_by_git()


def exists_from(md: Path, ref: str) -> bool:
    """True if ref exists relative to the Markdown file's folder or to the repository root, or is a git-ignored path."""
    ref = ref.rstrip("/") or "."
    if ref in GIT_IGNORED:
        return True
    return (md.parent / ref).exists() or (REPO / ref).exists()


def code_outside_fences(text: str) -> str:
    """Drop fenced and indented code blocks, which hold commands and example output rather than references."""
    out, fenced = [], False
    for line in text.split("\n"):
        if line.lstrip().startswith("```"):
            fenced = not fenced
            continue
        if fenced or line.startswith("    "):
            continue
        out.append(line)
    return "\n".join(out)


class TestMarkdownReferences(unittest.TestCase):
    def test_there_are_readmes_to_check(self):
        names = {str(p.relative_to(REPO)) for p in MARKDOWN}
        self.assertIn("README.md", names)
        self.assertIn("test/simulations/README.md", names)
        self.assertIn("test/plotting-tools/README.md", names)
        self.assertIn("test/assembly/README.md", names)

    def test_markdown_links_resolve(self):
        problems = []
        for md in MARKDOWN:
            for target in LINK.findall(md.read_text()):
                if re.match(r"^(https?:|mailto:|#)", target):
                    continue
                path = target.split("#", 1)[0]
                if path and not (md.parent / path).exists():
                    problems.append(f"{md.relative_to(REPO)}: broken link {target}")
        self.assertEqual(problems, [])

    def test_backticked_file_names_exist(self):
        problems = []
        for md in MARKDOWN:
            for token in BACKTICK.findall(code_outside_fences(md.read_text())):
                if not PATHLIKE.match(token) or (token.startswith(("-", ".")) and "/" not in token):
                    continue
                is_dir = token.endswith("/") and "/" in token.rstrip("/") + "/"
                has_ext = token.rsplit(".", 1)[-1] in FILE_EXTENSIONS and "." in token
                if not (is_dir or has_ext):
                    continue
                ok = exists_from(md, token) if "/" in token else token in BASENAMES
                if not ok:
                    problems.append(f"{md.relative_to(REPO)}: `{token}` does not exist")
        self.assertEqual(problems, [], "stale file references in the documentation")


class TestFolderReadmesCoverTheirFolders(unittest.TestCase):
    """Every program or tool in a sub-folder must be described in that folder's README."""

    def check(self, folder: str, pattern: str):
        readme = (REPO / folder / "README.md").read_text()
        missing = [p.name for p in sorted((REPO / folder).glob(pattern)) if p.name not in readme]
        self.assertEqual(missing, [], f"{folder}/README.md does not mention these files")

    def test_simulations_readme_lists_every_source_file(self):
        self.check("test/simulations", "*.cpp")
        self.check("test/simulations", "*.h")

    def test_assembly_readme_lists_every_file(self):
        for pattern in ("*.S", "*.cpp", "*.h", "*.inc"):
            self.check("test/assembly", pattern)

    def test_plotting_tools_readme_lists_every_tool(self):
        self.check("test/plotting-tools", "*.py")
        self.check("test/plotting-tools", "*.gp")

    def test_every_committed_csv_is_in_the_simulations_readme_and_plot_table(self):
        sims = (REPO / "test/simulations/README.md").read_text()
        plotting = (REPO / "test/plotting-tools/README.md").read_text()
        for csv_file in sorted((REPO / "test" / "plots").glob("*.csv_file")):
            self.assertIn(csv_file.name, sims, f"{csv_file.name} is not in the simulations README")
            self.assertIn(csv_file.name, plotting, f"{csv_file.name} is not in the plotting-tools README")

    def test_every_committed_svg_is_in_the_plotting_tools_readme(self):
        plotting = (REPO / "test/plotting-tools/README.md").read_text()
        for svg in sorted((REPO / "test" / "plots").glob("*.svg")):
            self.assertIn(f"`{svg.stem}`", plotting, f"{svg.name} is not in the plotting-tools README")


def avr_header_definitions():
    """The macros avr-libc defines for the ATmega328P, or None if avr-gcc is not installed."""
    if shutil.which("avr-gcc") is None:
        return None
    out = subprocess.run(
        ["avr-gcc", "-mmcu=atmega328p", "-dM", "-E", "-x", "c", "-"],
        input="#include <avr/io.h>\n",
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    return dict(re.findall(r"#define (\w+) (.*)", out))


AVR_DEFS = avr_header_definitions()
REGISTER_ROW = re.compile(
    r"^\| `(\w+)` \| (0x[0-9A-F]{2})(?:-(0x[0-9A-F]{2}))? \| (0x[0-9A-F]{2}|-) \| ([^|]+) \| ([^|]*) \| ", re.MULTILINE
)


@unittest.skipIf(AVR_DEFS is None, "avr-gcc is not installed")
class TestRegisterTables(unittest.TestCase):
    """Every address, width and bit position in the README's register tables must match the avr-gcc header."""

    @classmethod
    def setUpClass(cls):
        text = (REPO / "README.md").read_text()
        start = text.index("### Registers")
        end = text.index("### Clock and clock cycles")
        cls.rows = REGISTER_ROW.findall(text[start:end])

    def test_the_tables_are_not_empty(self):
        self.assertGreaterEqual(len(self.rows), 40)

    def test_addresses_and_widths_match_the_header(self):
        problems = []
        for name, data, data_high, io, width, _bits in self.rows:
            m = re.match(r"_SFR_(IO|MEM)(8|16)\((0x[0-9A-Fa-f]+)\)", AVR_DEFS[name])
            kind, header_width, address = m.group(1), int(m.group(2)), int(m.group(3), 16)
            expected_data = address + 0x20 if kind == "IO" else address
            if int(data, 16) != expected_data:
                problems.append(f"{name}: data address {data}, header says 0x{expected_data:02X}")
            if bool(data_high) != (header_width == 16):
                problems.append(f"{name}: address range does not match a {header_width}-bit register")
            if data_high and int(data_high, 16) != expected_data + 1:
                problems.append(f"{name}: high byte is not at the next address")
            expected_io = f"0x{address:02X}" if kind == "IO" else "-"
            if io != expected_io:
                problems.append(f"{name}: I/O address {io}, header says {expected_io}")
            if not width.startswith("16" if header_width == 16 else "8"):
                problems.append(f"{name}: width {width}, header says {header_width}")
        self.assertEqual(problems, [])

    def test_bit_names_sit_at_the_bit_positions_listed(self):
        problems = []
        checked = 0
        for name, *_rest, bits in [(r[0], r[5]) for r in self.rows]:
            if bits.strip() in ("", "all 8 bits"):
                continue
            names = bits.split()
            if len(names) != 8:
                problems.append(f"{name}: {len(names)} bit names, expected 8")
                continue
            for index, bit_name in enumerate(names):
                if bit_name == "-":
                    continue
                key = f"SREG_{bit_name}" if name == "SREG" else bit_name
                value = int(re.sub(r"[()]", "", AVR_DEFS[key]))
                checked += 1
                if value != 7 - index:
                    problems.append(f"{name}: {bit_name} is bit {value} in the header, listed as bit {7 - index}")
        self.assertEqual(problems, [])
        self.assertGreater(checked, 80)


@unittest.skipIf(shutil.which("avr-gcc") is None, "avr-gcc is not installed")
class TestAssemblyWorkflowInReadme(unittest.TestCase):
    """The commands the README tells you to run on blink.S must work, and its numbers must be true."""

    def test_documented_commands_run_and_the_size_is_right(self):
        readme = (REPO / "README.md").read_text()
        claimed = int(re.search(r"`test/assembly/blink\.S` \((\d+) bytes of flash\)", readme).group(1))
        with tempfile.TemporaryDirectory() as tmp:
            elf = Path(tmp) / "blink.elf"
            hexfile = Path(tmp) / "blink.hex"

            def run(*cmd):
                return subprocess.run(cmd, cwd=REPO, capture_output=True, text=True, check=True).stdout

            run("avr-gcc", "-mmcu=atmega328p", "-nostdlib", "-Itest/assembly", "-o", str(elf), "test/assembly/blink.S")
            size = run("avr-size", str(elf)).split("\n")[1].split()
            self.assertEqual(int(size[0]), claimed, "README says blink.S is a different size")
            self.assertIn("sbi", run("avr-objdump", "-d", str(elf)))
            self.assertIn("loop", run("avr-nm", "-n", str(elf)))
            run("avr-objcopy", "-O", "ihex", "-R", ".eeprom", str(elf), str(hexfile))
            self.assertTrue(hexfile.read_text().startswith(":"))


class TestDitherTemperatureSection(unittest.TestCase):
    """Numbers in "Why dithering matters for a temperature reading" are recomputed from the beta model and the CSVs."""

    B, R25, T25, R_FIXED, VREF = 3950.0, 10e3, 298.15, 10e3, 5.0

    @classmethod
    def setUpClass(cls):
        text = (REPO / "README.md").read_text()
        start = text.index("## Why dithering matters for a temperature reading")
        cls.section = text[start : text.index("## Simulation: Uno ADC with vs without dither")]

    def counts(self, c):
        r = self.R25 * math.exp(self.B * (1 / (c + 273.15) - 1 / self.T25))
        return self.VREF * self.R_FIXED / (self.R_FIXED + r) / self.VREF * 1024, r

    def temperature(self, counts):
        v = counts * self.VREF / 1024
        r = self.R_FIXED * (self.VREF - v) / v
        return 1 / (1 / self.T25 + math.log(r / self.R25) / self.B) - 273.15

    def per_code(self, c):
        n = self.counts(c)[0]
        return abs(self.temperature(n + 0.5) - self.temperature(n - 0.5))

    def test_one_code_table_matches_the_model(self):
        rows = re.findall(r"^\| (\d+) °C \| ([\d.]+) °C \| ±([\d.]+) °C \|$", self.section, re.MULTILINE)
        self.assertEqual(len(rows), 5)
        for t, step, half in rows:
            self.assertAlmostEqual(float(step), self.per_code(int(t)), delta=0.0006, msg=t)
            self.assertAlmostEqual(float(half), self.per_code(int(t)) / 2, delta=0.0006, msg=t)

    def test_worked_example_matches_the_model_and_the_csv(self):
        n, r = self.counts(85.0)
        code = round(n)
        self.assertIn(f"{r:.1f} Ω", self.section)
        self.assertIn(f"{n * self.VREF / 1024:.4f} V", self.section)
        self.assertIn(f"{n:.2f}", self.section)
        self.assertIn(f"| {code} |", self.section)
        plain = self.temperature(code)
        self.assertIn(f"{plain:.3f} °C (error {plain - 85:+.3f} °C)", self.section)
        with open(REPO / "test/plots/dither_temperature_hot.csv", newline="") as f:
            row = next(r for r in csv.DictReader(f) if abs(float(r["T_true_C"]) - 85.0) < 1e-9)
        dith = float(row["T_dither_C"])
        self.assertIn(f"{dith:.3f} °C (error {dith - 85:+.3f} °C)", self.section)

    def test_range_table_matches_the_csv(self):
        with open(REPO / "test/plots/dither_temperature_range.csv", newline="") as f:
            data = {int(r["T_C"]): r for r in csv.DictReader(f)}
        rows = re.findall(r"^\| (\d+) °C \| ([\d.]+) °C \| ([\d.]+) °C \| ([\d.]+) °C \|$", self.section, re.MULTILINE)
        self.assertEqual(len(rows), 3)
        for t, step, plain, dith in rows:
            d = data[int(t)]
            self.assertEqual(
                (step, plain, dith), (d["C_per_code"], d["rms_nodither_C"], d["rms_dither_C"]), msg=f"{t} C"
            )

    def test_dither_is_better_everywhere_in_the_csv(self):
        with open(REPO / "test/plots/dither_temperature_range.csv", newline="") as f:
            for r in csv.DictReader(f):
                self.assertLess(float(r["rms_dither_C"]) * 3, float(r["rms_nodither_C"]), msg=r["T_C"])
                self.assertLess(float(r["max_dither_C"]), float(r["max_nodither_C"]) * 0.6 + 1e-9, msg=r["T_C"])

    def test_the_limits_are_stated(self):
        for phrase in ("modelled", "not measured", "resolution, not accuracy", "Not on the chip yet"):
            self.assertIn(phrase, self.section)


if __name__ == "__main__":
    unittest.main()
