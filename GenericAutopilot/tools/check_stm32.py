#!/usr/bin/env python3
"""Runs the STM32 example in the QEMU emulator and compares its results with those of the desktop program.

Usage: check_stm32.py <gaf_stm32f4.elf> <baseline directory>

The numbers may differ as little as between desktop computers; see check_baselines.py.
"""
import pathlib
import re
import subprocess
import sys
import threading

from check_baselines import FILES, differences, reduced

TIMEOUT_S = 100
# An STM32F405 with a Cortex-M4. The second serial port is USART2.
QEMU = ["qemu-system-arm", "-M", "olimex-stm32-h405", "-display", "none", "-monitor", "none",
        "-serial", "null", "-serial", "stdio", "-kernel"]


def serial_output(program):
    """Everything up to the line that ends the run. The program itself never ends."""
    process = subprocess.Popen(QEMU + [program], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, text=True)
    timer = threading.Timer(TIMEOUT_S, process.kill)
    timer.start()
    lines = []
    for line in process.stdout:
        lines.append(line.rstrip("\r\n"))
        if line.startswith(("# finished: ", "# stopped: ")):
            break
    timer.cancel()
    process.kill()
    process.wait()
    return lines


def main():
    program, baseline = sys.argv[1], pathlib.Path(sys.argv[2])
    lines = serial_output(program)
    if not lines or lines[-1] != "# finished: ok":
        print("the run did not end well. Last lines:", *lines[-10:], sep="\n")
        return 1
    marked = [line[2:] for line in lines if line.startswith("# ")]
    report = marked.index("file: report.txt") + 1
    files = {
        "properties.csv": [line for line in lines if not line.startswith("#")],
        "events.csv": [line for line in marked[:report] if re.match(r"\d+,", line)],
        "report.txt": marked[report:marked.index("file: timing.csv")],
    }
    failed = False
    for name in FILES:
        expected = (baseline / name).read_text(encoding="utf-8").splitlines()
        expected = expected[1:] if name == "events.csv" else expected
        found = list(differences(name, expected, reduced(name, "\n".join(files[name]))))
        print(f"{name}: {len(found)} differences in {len(expected)} lines", *found[:5], sep="\n")
        failed = failed or bool(found)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
