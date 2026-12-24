#!/usr/bin/env python3
"""Tests of tools/plot_run.py. Usage: plot_run_tests.py <gaf_run> <configurations>

They check the data that the page draws, not how a browser shows it.
"""
import json
import math
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
import plot_run  # noqa: E402

PROGRAM, CONFIGURATIONS = "", ""
HEADER = "time-ns,property,type,unit,value,quality\n"


class Plot_run_test(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = pathlib.Path(directory.name)

    def read(self, rows):
        (self.directory / "properties.csv").write_text(HEADER + rows, encoding="utf-8")
        return plot_run.read_log(self.directory / "properties.csv")

    def charts(self, rows):
        return plot_run.time_charts(self.read(rows)[0])

    def test_groups_the_same_quantity(self):
        charts = self.charts("0,/target/height,float64,m,3,valid\n0,/true/height,float64,m,1,valid\n"
                             "0,/true/speed,float64,m/s,1,valid\n0,/other/height,float64,ft,1,valid\n")
        self.assertEqual([(c["title"], c["unit"], [line["name"] for line in c["lines"]]) for c in charts],
                         [("Height", "m", ["target", "true"]), ("Speed", "m/s", ["speed"]), ("Height", "ft", ["height"])])

    def test_groups_few_neighbors_only(self):
        few = "".join(f"0,/signal/{name},float64,1,1,valid\n" for name in ("a", "b", "c"))
        self.assertEqual([(c["title"], len(c["lines"])) for c in self.charts(few)], [("A, b, c", 3)])
        self.assertEqual([len(c["lines"]) for c in self.charts(few + "0,/signal/d,float64,1,1,valid\n")], [1] * 4)
        self.assertEqual([len(c["lines"]) for c in self.charts("0,/s/a,bool,1,true,valid\n0,/s/b,float64,1,1,valid\n")],
                         [1, 1])

    def test_leaves_gaps_where_a_value_is_not_valid(self):
        chart, = self.charts("0,/a,float64,m,5,never-written\n1000000000,/a,float64,m,6,valid\n2000000000,/a,float64,m,6,invalid\n")
        self.assertEqual(chart["lines"][0]["values"], [None, 6.0, None])
        self.assertEqual(chart["lines"][0]["times"], [0.0, 1.0, 2.0])

    def test_skips_other_output_in_a_serial_capture(self):
        rows = '0,/a,float64,m,5,valid\n# 0,info,"state changed,x\n# \n1000000000,/a,float64,m,6,valid\n# finished: ok\n'
        file = self.directory / "properties.csv"
        file.write_text("# system: x\n" + HEADER + rows, encoding="utf-8")
        self.assertEqual([p.values for p in plot_run.read_log(file)[0]], [[[5.0], [6.0]]])
        file.write_text("# system: x\n" + HEADER + "# x\nbad\n", encoding="utf-8")
        with self.assertRaisesRegex(plot_run.Bad_log, "properties.csv:4: "):
            plot_run.read_log(file)

    def test_shows_angles_in_degrees(self):
        chart, = self.charts(f"0,/heading,float64,rad,{math.pi},valid\n")
        self.assertEqual((chart["unit"], chart["lines"][0]["values"], chart["lines"][0]["wraps"]), ("°", [180.0], True))

    def test_shows_an_attitude_as_yaw_pitch_and_roll(self):
        for expected in ([30.0, 0.0, 0.0], [0.0, 30.0, 0.0], [0.0, 0.0, 30.0], [120.0, -40.0, 170.0]):
            y, p, r = (math.radians(angle) / 2 for angle in expected)
            c, s = math.cos, math.sin
            quaternion = [c(r) * c(p) * c(y) + s(r) * s(p) * s(y), s(r) * c(p) * c(y) - c(r) * s(p) * s(y),
                          c(r) * s(p) * c(y) + s(r) * c(p) * s(y), c(r) * c(p) * s(y) - s(r) * s(p) * c(y)]
            for actual, wanted in zip(plot_run.yaw_pitch_roll(quaternion), expected):
                self.assertAlmostEqual(actual, wanted, places=9)

    def test_draws_a_path_from_north_and_east(self):
        line, = plot_run.paths(self.read("0,/true/north,float64,m,1,valid\n0,/true/east,float64,m,2,valid\n"
                                         "1,/true/north,float64,m,3,valid\n1,/true/east,float64,m,4,invalid\n")[0])
        self.assertEqual((line["name"], line["north"], line["east"]), ("true", [1.0, None], [2.0, None]))
        line, = plot_run.paths(self.read("0,/arm/ned,vector3,m,1 2 3,valid\n")[0])
        self.assertEqual((line["name"], line["north"], line["east"]), ("arm", [1.0], [2.0]))

    def test_names_what_it_does_not_draw(self):
        self.assertEqual(self.read('0,/note,text,1,"a,b",valid\n0,/a,int32,1,1,valid\n')[1], ["/note"])

    def test_reports_damaged_logs(self):
        for rows, reason in (("", "nothing"), ("0,/a,float64,m,1\n", ":2: 5 fields"), ("x,/a,float64,m,1,valid\n", ":2: cannot"),
                             ("0,/a,float64,m,nan,valid\n", ":2: cannot"), ("0,/a,vector3,m,1 2,valid\n", ":2: cannot"),
                             ("5,/a,float64,m,1,valid\n4,/a,float64,m,1,valid\n", ":3: time goes back"),
                             ("0,/a,float64,m,1,valid\n0,/a,int32,m,1,valid\n", ":3: /a changes")):
            with self.assertRaisesRegex(plot_run.Bad_log, reason):
                self.read(rows)

    def test_text_from_the_log_cannot_end_the_script(self):
        page = plot_run.page("</script><b>", self.read("0,/a,float64,m,1,valid\n")[0], [])
        self.assertNotIn("</script><b>", page)

    def test_draws_a_real_run(self):
        subprocess.run([PROGRAM, pathlib.Path(CONFIGURATIONS) / "helicopter-hold.xml", "--output", self.directory],
                       check=True, stdout=subprocess.DEVNULL)
        command = [sys.executable, ROOT / "tools" / "plot_run.py", self.directory]
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
        page = (self.directory / "plots.html").read_text(encoding="utf-8")
        data = json.loads(page.split("const DATA = ", 1)[1].split(";\n", 1)[0])
        height = data["charts"][0]
        self.assertEqual((height["title"], [line["name"] for line in height["lines"]]), ("Height", ["target", "true", "measured"]))
        self.assertAlmostEqual(height["lines"][1]["values"][-1], 30.0, delta=0.2)
        self.assertEqual([line["name"] for line in data["paths"]], ["true", "measured"])
        (self.directory / "properties.csv").unlink()
        self.assertEqual(subprocess.run(command, stderr=subprocess.DEVNULL, check=False).returncode, 1)


if __name__ == "__main__":
    PROGRAM, CONFIGURATIONS = sys.argv[1:3]
    unittest.main(argv=sys.argv[:1])
