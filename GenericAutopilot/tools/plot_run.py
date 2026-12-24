#!/usr/bin/env python3
"""Draws the recorded properties of a run as a web page.

Usage: plot_run.py <log directory> [--output <file>] [--open]

Reads properties.csv and writes plots.html beside it, or the file given with --output. The page needs no
network and no other files. --open shows it in the browser. Only Python's standard library is needed.

- Properties with the same name, type, and unit share a chart, such as /true/height and /measured/height.
  The others share one with up to two neighbors of the same type and unit, such as /signal/clean and /signal/smooth.
- A vector gives one line per element. An attitude is shown as yaw, pitch, and roll.
- Angles are shown in degrees, although logs hold radians.
- "north" and "east" beside each other, or a vector named "ned", also give a map of the path.
- A line has a gap where the value was not valid.
- Lines that start with "#" are skipped. The STM32 example puts its other output there.
"""
import argparse
import csv
import json
import math
import pathlib
import sys
import webbrowser

HEADER = ["time-ns", "property", "type", "unit", "value", "quality"]
SCALARS = {"float64", "float32", "int32", "int64", "uint32", "bool"}
STEPPED = {"int32", "int64", "uint32", "bool"}
DEGREES = {"rad": "°", "rad/s": "°/s"}
ELEMENTS = {"vector3": 3, "attitude": 4}
MAXIMUM_NEIGHBORS = 3


class Bad_log(Exception):
    """The log cannot be drawn. The text says why."""


class Property:
    def __init__(self, path, type_name, unit):
        self.path, self.type, self.unit = path, type_name, unit
        self.parent, _, self.name = path.rpartition("/")
        self.times, self.values = [], []  # seconds, and a list of numbers or None


def numbers(type_name, text):
    if type_name == "bool":
        return [{"false": 0.0, "true": 1.0}[text]]
    values = [float(part) for part in text.split(" ")]
    if len(values) != ELEMENTS.get(type_name, 1) or not all(map(math.isfinite, values)):
        raise ValueError(text)
    return values


def read_log(path):
    """Returns the properties that can be drawn, and the paths of those that cannot."""
    properties, skipped, last_time = {}, [], -1
    with open(path, encoding="utf-8", newline="") as file:
        # A line that is skipped still counts, so that error messages give the right line.
        lines = [(number, line) for number, line in enumerate(file, 1) if not line.startswith("#")]
        rows = csv.reader(line for _, line in lines)
        if next(rows, None) != HEADER:
            raise Bad_log(f"{path}: not a property log, its first line should be {','.join(HEADER)}")
        for row in rows:
            where = f"{path}:{lines[rows.line_num - 1][0]}"
            if len(row) != len(HEADER):
                raise Bad_log(f"{where}: {len(row)} fields instead of {len(HEADER)}")
            time_text, name, type_name, unit, value, quality = row
            try:
                time = int(time_text)
                if type_name not in SCALARS and type_name not in ELEMENTS:
                    if name not in skipped:
                        skipped.append(name)
                    continue
                parsed = numbers(type_name, value) if quality == "valid" else None
            except (KeyError, ValueError):
                raise Bad_log(f"{where}: cannot read time '{time_text}' or value '{value}'") from None
            if time < last_time:
                raise Bad_log(f"{where}: time goes back. Logs of a system that was reset cannot be drawn")
            last_time = time
            entry = properties.setdefault(name, Property(name, type_name, unit))
            if (entry.type, entry.unit) != (type_name, unit):
                raise Bad_log(f"{where}: {name} changes its type or unit")
            entry.times.append(time / 1e9)
            entry.values.append(parsed)
    if not properties:
        raise Bad_log(f"{path}: holds nothing that can be drawn")
    return list(properties.values()), skipped


def yaw_pitch_roll(quaternion):
    """Degrees, for a unit quaternion w x y z from body to north-east-down."""
    w, x, y, z = quaternion
    yaw = math.atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z))
    pitch = math.asin(max(-1.0, min(1.0, 2 * (w * y - z * x))))
    roll = math.atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y))
    return [math.degrees(angle) for angle in (yaw, pitch, roll)]


def rounded(value):
    return None if value is None else float(f"{value:.7g}")


def lines_of(entry, label):
    """One line per scalar, three per vector or attitude."""
    values = entry.values
    if entry.type == "attitude":
        names, scale = ["yaw", "pitch", "roll"], 1.0
        values = [None if v is None else yaw_pitch_roll(v) for v in values]
    else:
        names = ["x", "y", "z"] if entry.type == "vector3" else [label]
        scale = math.degrees(1.0) if entry.unit in DEGREES else 1.0
    is_angle = entry.type == "attitude" or entry.unit == "rad"
    return [{"name": name, "path": entry.path, "stepped": entry.type in STEPPED, "wraps": is_angle,
             "times": entry.times, "values": [None if v is None else rounded(v[i] * scale) for v in values]}
            for i, name in enumerate(names)]


def titled(name):
    return name.replace("-", " ").capitalize()


def time_charts(properties):
    """Groups properties into charts, in the order in which they were recorded."""
    same_name, neighbors = {}, {}
    scalars = [p for p in properties if p.type in SCALARS]
    for entry in scalars:
        same_name.setdefault((entry.name, entry.type, entry.unit), []).append(entry)
    for entry in scalars:
        if len(same_name[entry.name, entry.type, entry.unit]) == 1:
            neighbors.setdefault((entry.parent, entry.type, entry.unit), []).append(entry)

    charts, drawn = [], set()
    for entry in properties:
        if entry.path in drawn:
            continue
        group, title = [entry], titled(entry.name)
        if entry.type in SCALARS:
            alike = same_name[entry.name, entry.type, entry.unit]
            beside = neighbors.get((entry.parent, entry.type, entry.unit), [])
            if len(alike) > 1:
                group = alike
            elif 1 < len(beside) <= MAXIMUM_NEIGHBORS:
                group, title = beside, titled(", ".join(p.name for p in beside))
        by_parent = len(group) > 1 and len({p.name for p in group}) == 1
        lines = [line for p in group
                 for line in lines_of(p, (p.parent.strip("/") if by_parent else p.name) or p.name)]
        unit = "°" if entry.type == "attitude" else DEGREES.get(entry.unit, "" if entry.unit == "1" else entry.unit)
        charts.append({"title": title, "unit": unit, "lines": lines})
        drawn.update(p.path for p in group)
    return charts


def paths(properties):
    """Lines on the map, as lists of north and east in meters."""
    by_path, lines = {p.path: p for p in properties if p.unit == "m"}, []
    for entry in by_path.values():
        label, source = entry.parent.strip("/") or entry.name, entry.path
        if entry.type == "vector3" and entry.name == "ned":
            pairs = [(None, None) if v is None else (v[0], v[1]) for v in entry.values]
        elif entry.type in SCALARS and entry.name == "north" and f"{entry.parent}/east" in by_path:
            east = by_path[f"{entry.parent}/east"]
            if east.type not in SCALARS or east.times != entry.times:
                continue  # recorded at different rates, so there are no pairs
            source = entry.parent or entry.path
            pairs = [(None, None) if n is None or e is None else (n[0], e[0])
                     for n, e in zip(entry.values, east.values)]
        else:
            continue
        lines.append({"name": label, "path": source, "times": entry.times,
                      "north": [rounded(n) for n, _ in pairs], "east": [rounded(e) for _, e in pairs]})
    return lines


def page(title, properties, skipped):
    data = {"title": title, "charts": time_charts(properties), "paths": paths(properties), "skipped": skipped}
    # "<" could otherwise end the script element early.
    text = json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c")
    template = pathlib.Path(__file__).with_name("plot_run.html").read_text(encoding="utf-8")
    return template.replace("/*DATA*/null", text)


def main():
    parser = argparse.ArgumentParser(description="Draws the recorded properties of a run as a web page.")
    parser.add_argument("log", type=pathlib.Path, help="log directory of the run")
    parser.add_argument("--output", type=pathlib.Path, help="page to write; by default plots.html in the log directory")
    parser.add_argument("--open", action="store_true", help="show the page in the browser")
    arguments = parser.parse_args()
    output = arguments.output or arguments.log / "plots.html"
    try:
        properties, skipped = read_log(arguments.log / "properties.csv")
        output.write_text(page(arguments.log.resolve().name, properties, skipped), encoding="utf-8")
    except (Bad_log, OSError, UnicodeDecodeError) as error:
        print(error, file=sys.stderr)
        return 1
    print(f"Plots: {output}")
    if arguments.open and not webbrowser.open(output.resolve().as_uri()):
        print("No browser could be started. Open the file yourself.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
