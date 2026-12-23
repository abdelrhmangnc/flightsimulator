#!/usr/bin/env python3
"""Runs the example configurations and compares their logs with the stored baselines.

Usage: check_baselines.py <gaf_run> <configurations> <baselines> <work directory> [--update]

Text and times must match exactly. Numbers may differ by a tiny amount, because other compilers,
libraries, and processors round differently. --update replaces the baselines: do that only after
finding out why the results changed.
"""
import math
import pathlib
import subprocess
import sys

NAMES = ("signals", "rover", "multirotor", "boat", "helicopter", "helicopter-hold",
         "replay", "tutorial", "attitude")
FILES = ("properties.csv", "events.csv", "report.txt")
# Keeps the stored files small: only rows at whole multiples of this time are compared.
PROPERTY_INTERVAL_NS = 500_000_000
NUMERIC_TYPES = {"float64", "vector3", "attitude"}
RELATIVE_TOLERANCE = 1e-9
ABSOLUTE_TOLERANCE = 1e-9


def reduced(name, text):
    lines = text.splitlines()
    if name != "properties.csv":
        return lines
    return lines[:1] + [line for line in lines[1:] if int(line.split(",", 1)[0]) % PROPERTY_INTERVAL_NS == 0]


def are_same_numbers(a, b):
    """Compares numbers separated by spaces: one, or those of a vector or attitude."""
    a, b = a.split(" "), b.split(" ")
    try:
        return len(a) == len(b) and all(
            math.isclose(float(x), float(y), rel_tol=RELATIVE_TOLERANCE, abs_tol=ABSOLUTE_TOLERANCE)
            for x, y in zip(a, b))
    except ValueError:
        return False


def is_same_line(name, expected, actual):
    if expected == actual:
        return True
    a, b = expected.split(","), actual.split(",")
    # Column 4 of properties.csv is the value. Everything else is exact.
    return (name == "properties.csv" and len(a) == len(b) == 6 and a[2] in NUMERIC_TYPES and a[:4] == b[:4]
            and a[5] == b[5] and are_same_numbers(a[4], b[4]))


def differences(name, expected, actual):
    if len(expected) != len(actual):
        yield f"{len(actual)} lines instead of {len(expected)}"
    for number, (a, b) in enumerate(zip(expected, actual), 1):
        if not is_same_line(name, a, b):
            yield f"line {number}\n    expected {a}\n    actual   {b}"


def main():
    program, configurations, baselines, work = (pathlib.Path(a) for a in sys.argv[1:5])
    update = sys.argv[5:] == ["--update"]
    failed = False
    for name in NAMES:
        output = work / name
        subprocess.run([program, configurations / f"{name}.xml", "--output", output], check=True,
                       stdout=subprocess.DEVNULL)
        for file in FILES:
            actual = reduced(file, (output / file).read_text(encoding="utf-8"))
            stored = baselines / name / file
            if update:
                stored.parent.mkdir(parents=True, exist_ok=True)
                stored.write_text("\n".join(actual) + "\n", encoding="utf-8")
                continue
            found = list(differences(file, stored.read_text(encoding="utf-8").splitlines(), actual))
            for problem in found[:5]:
                print(f"{name}/{file}: {problem}")
            if len(found) > 5:
                print(f"{name}/{file}: {len(found) - 5} more differences")
            failed = failed or bool(found)
    if not failed:
        print("baselines updated" if update else "results match the baselines")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
