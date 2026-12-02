"""Check that cross-references in the Markdown documentation point at files that exist. Standard library only.

Two kinds of reference are checked in every .md file in the repository:
  1. Markdown links and images: [text](path) and ![alt](path).
  2. File names in backticks, such as `src/main.cpp`, `../plots/`, or `sim_analog.cpp`.
"""

import os
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SKIP_DIRS = {".git", ".venv", "build", ".ruff_cache", "__pycache__", ".pio", "node_modules"}
FILE_EXTENSIONS = ("cpp", "h", "py", "gp", "csv", "svg", "png", "md", "ini", "toml", "yml", "lock", "txt", "S", "inc")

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


def exists_from(md: Path, ref: str) -> bool:
    """True if ref exists relative to the Markdown file's folder or to the repository root."""
    ref = ref.rstrip("/") or "."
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
        for csv in sorted((REPO / "test" / "plots").glob("*.csv")):
            self.assertIn(csv.name, sims, f"{csv.name} is not in the simulations README")
            self.assertIn(csv.name, plotting, f"{csv.name} is not in the plotting-tools README")

    def test_every_committed_svg_is_in_the_plotting_tools_readme(self):
        plotting = (REPO / "test/plotting-tools/README.md").read_text()
        for svg in sorted((REPO / "test" / "plots").glob("*.svg")):
            self.assertIn(f"`{svg.stem}`", plotting, f"{svg.name} is not in the plotting-tools README")


if __name__ == "__main__":
    unittest.main()
