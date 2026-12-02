"""Unit tests for test/plotting-tools/make_svg.py and for the SVG files the README references. Standard library only."""

import itertools
import os
import re
import shutil
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import ClassVar

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "test" / "plotting-tools"))
import make_svg  # noqa: E402

SVG_NS = "{http://www.w3.org/2000/svg}"


class InTempDir(unittest.TestCase):
    """Point make_svg.PLOTS_DIR at an empty temp folder and run in a temp working directory.

    No repo file is touched, and the tests do not depend on the working directory.
    """

    def setUp(self):
        self._old_cwd = os.getcwd()
        self._old_plots = make_svg.PLOTS_DIR
        self._tmp = tempfile.TemporaryDirectory()
        os.chdir(self._tmp.name)
        self.plots = Path(self._tmp.name) / "plots"
        self.plots.mkdir()
        make_svg.PLOTS_DIR = self.plots

    def tearDown(self):
        make_svg.PLOTS_DIR = self._old_plots
        os.chdir(self._old_cwd)
        self._tmp.cleanup()

    def read_svg(self, name):
        return ET.parse(self.plots / f"{name}.svg").getroot()


class TestRows(InTempDir):
    def test_reads_csv_into_dicts(self):
        Path("t.csv").write_text("a,b\n1,2\n3,4\n")
        self.assertEqual(make_svg.rows("t.csv"), [{"a": "1", "b": "2"}, {"a": "3", "b": "4"}])

    def test_header_only_file_gives_no_rows(self):
        Path("t.csv").write_text("a,b\n")
        self.assertEqual(make_svg.rows("t.csv"), [])

    def test_missing_file_raises(self):
        with self.assertRaises(FileNotFoundError):
            make_svg.rows("nope.csv")


class TestTicks(unittest.TestCase):
    def test_ticks_lie_within_range_and_ascend(self):
        for lo, hi in [(0, 100), (-10, 50), (0, 1), (4.9, 5.0), (0.0, 0.3), (-0.2, 0.2), (0, 1023), (1e-3, 2e-3)]:
            t = make_svg.ticks(lo, hi)
            self.assertTrue(t, f"no ticks for {lo}..{hi}")
            self.assertEqual(t, sorted(t))
            self.assertTrue(all(lo - 1e-9 <= v <= hi + 1e-9 for v in t), f"{lo}..{hi}: {t}")

    def test_tick_count_is_reasonable(self):
        for lo, hi in [(0, 100), (-10, 50), (0, 1023), (0, 7)]:
            self.assertLessEqual(len(make_svg.ticks(lo, hi, 8)), 12)
            self.assertGreaterEqual(len(make_svg.ticks(lo, hi, 8)), 2)

    def test_zero_span_does_not_crash(self):
        self.assertTrue(make_svg.ticks(5, 5))

    def test_ticks_are_evenly_spaced(self):
        t = make_svg.ticks(-10, 50)
        gaps = {round(b - a, 9) for a, b in itertools.pairwise(t)}
        self.assertEqual(len(gaps), 1)


class TestFrame(unittest.TestCase):
    def test_scales_map_range_onto_plot_area(self):
        _, sx, sy = make_svg.frame("t", "x", "y", 0, 10, 0, 100, [0, 10], [0, 100])
        self.assertAlmostEqual(sx(0), make_svg.L)
        self.assertAlmostEqual(sx(10), make_svg.W - make_svg.R)
        self.assertAlmostEqual(sy(0), make_svg.H - make_svg.B)
        self.assertAlmostEqual(sy(100), make_svg.T)
        self.assertGreater(sx(5), sx(0))
        self.assertLess(sy(50), sy(0))  # SVG y grows downward, so larger values sit higher

    def test_frame_contains_labels(self):
        s, _, _ = make_svg.frame("My title", "X label", "Y label", 0, 1, 0, 1, [0, 1], [0, 1])
        text = "\n".join(s)
        for word in ("My title", "X label", "Y label"):
            self.assertIn(word, text)


class TestLines(InTempDir):
    DATA: ClassVar[list[dict[str, str]]] = [
        {"x": "0", "a": "1", "b": "5"},
        {"x": "1", "a": "2", "b": "4"},
        {"x": "2", "a": "3", "b": "3"},
    ]

    def test_one_polyline_per_series_with_a_point_per_row(self):
        make_svg.lines("t", "Title", "Y", self.DATA, "x", [("A", "a"), ("B", "b")])
        polys = self.read_svg("t").findall(f"{SVG_NS}polyline")
        self.assertEqual(len(polys), 2)
        for p in polys:
            self.assertEqual(len(p.get("points").split()), 3)

    def test_legend_lists_each_series(self):
        make_svg.lines("t", "Title", "Y", self.DATA, "x", [("Alpha", "a"), ("Beta", "b")])
        texts = {e.text for e in self.read_svg("t").iter(f"{SVG_NS}text")}
        self.assertTrue({"Alpha", "Beta", "Title"} <= texts)

    def test_constant_series_does_not_divide_by_zero(self):
        data = [{"x": "0", "a": "2"}, {"x": "1", "a": "2"}]
        make_svg.lines("flat", "T", "Y", data, "x", [("A", "a")])
        self.assertTrue((self.plots / "flat.svg").exists())

    def test_points_stay_inside_the_plot_area(self):
        make_svg.lines("t", "T", "Y", self.DATA, "x", [("A", "a")])
        pts = self.read_svg("t").find(f"{SVG_NS}polyline").get("points").split()
        for p in pts:
            x, y = map(float, p.split(","))
            self.assertTrue(make_svg.L <= x <= make_svg.W - make_svg.R)
            self.assertTrue(make_svg.T <= y <= make_svg.H - make_svg.B)


class TestBars(InTempDir):
    def test_one_bar_per_value_with_label(self):
        data = [{"v": "1"}, {"v": "2.5"}, {"v": "4"}]
        make_svg.bars("b", "T", "Y", data, "v", "#123456")
        root = self.read_svg("b")
        bars = [r for r in root.iter(f"{SVG_NS}rect") if r.get("fill") == "#123456"]
        self.assertEqual(len(bars), 3)
        heights = [float(r.get("height")) for r in bars]
        self.assertEqual(heights, sorted(heights))  # taller value, taller bar
        texts = {e.text for e in root.iter(f"{SVG_NS}text")}
        self.assertIn("2.5", texts)


class TestGroupedBars(InTempDir):
    def test_skips_zero_counts(self):
        data = [{"x": "0", "p": "3", "q": "0"}, {"x": "1", "p": "0", "q": "5"}, {"x": "2", "p": "2", "q": "2"}]
        make_svg.grouped_bars("g", "T", "X", "Y", data, "x", [("P", "p"), ("Q", "q")])
        rects = [r for r in self.read_svg("g").iter(f"{SVG_NS}rect") if r.get("fill-opacity")]
        # 4 data bars (zeros skipped) plus 2 legend swatches
        self.assertEqual(len(rects), 4 + 2)


class TestSave(InTempDir):
    def test_save_closes_svg(self):
        make_svg.save("s", ['<svg xmlns="http://www.w3.org/2000/svg">'])
        self.assertTrue((self.plots / "s.svg").read_text().rstrip().endswith("</svg>"))
        self.read_svg("s")  # parses as XML


class TestEndToEnd(InTempDir):
    """Run main() on copies of the committed CSVs and check every SVG is produced and well formed."""

    def setUp(self):
        super().setUp()
        for csv_file in (REPO / "test" / "plots").glob("*.csv"):
            shutil.copy(csv_file, self.plots)

    def test_default_plots_dir_is_test_plots(self):
        make_svg.PLOTS_DIR = self._old_plots
        self.assertEqual(self._old_plots, REPO / "test" / "plots")

    def test_main_generates_valid_svgs(self):
        make_svg.main()
        svgs = sorted(self.plots.glob("*.svg"))
        self.assertGreaterEqual(len(svgs), 28)
        for svg in svgs:
            root = ET.parse(svg).getroot()
            self.assertEqual(root.tag, f"{SVG_NS}svg", svg.name)
            self.assertIn("<rect", svg.read_text())

    def test_generated_svgs_match_committed_svgs(self):
        """The committed plots must be what make_svg.py produces from the committed CSVs."""
        make_svg.main()
        for svg in self.plots.glob("*.svg"):
            committed = REPO / "test" / "plots" / svg.name
            self.assertTrue(committed.is_file(), f"{svg.name} is not committed")
            self.assertEqual(svg.read_text(), committed.read_text(), f"{svg.name} is stale")

    def test_every_committed_svg_is_still_generated(self):
        make_svg.main()
        generated = {p.name for p in self.plots.glob("*.svg")}
        committed = {p.name for p in (REPO / "test" / "plots").glob("*.svg")}
        self.assertEqual(committed - generated, set(), "committed SVGs that make_svg.py no longer produces")


class TestCommittedPlots(unittest.TestCase):
    def test_readme_image_links_exist(self):
        readme = (REPO / "README.md").read_text()
        links = re.findall(r"!\[[^\]]*\]\(([^)]+)\)", readme)
        self.assertTrue(links)
        for link in links:
            self.assertTrue((REPO / link).is_file(), f"README links to missing file {link}")


if __name__ == "__main__":
    unittest.main()
