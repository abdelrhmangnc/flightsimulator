#!/usr/bin/env python3
"""Checks layer dependencies, and coding rules that the compiler and clang-tidy do not cover.

All public headers share one include root, so the compiler alone would not catch a header-only
dependency in the wrong direction. The table mirrors docs/architecture.md, section 2.
"""
import pathlib
import re
import sys

ALLOWED = {
    "core": set(),
    "math": {"core"},
    "diagnostics": {"core"},
    "properties": {"core", "diagnostics"},
    "hal": {"core", "diagnostics", "properties"},
    "interfaces": {"core", "diagnostics", "properties", "hal"},
    "configuration": {"core", "diagnostics", "properties", "interfaces"},
    "configuration_xml": {"core", "diagnostics", "properties", "configuration", "hal"},
    "components": {"core", "diagnostics", "properties", "interfaces", "configuration", "hal"},
    "logging": {"core", "diagnostics", "properties", "hal"},
    "simulation": {"core", "properties", "interfaces", "configuration", "components", "hal"},
    "jsbsim": {"core", "properties", "interfaces", "components", "hal", "math"},
    "demo": {"core", "properties", "interfaces", "components", "hal", "math"},
    "scheduler": {"core", "diagnostics", "properties", "interfaces", "configuration", "components", "hal"},
    "runtime": {"core", "diagnostics", "properties", "interfaces", "configuration", "components", "scheduler",
                "hal", "logging"},
    "desktop": {"core", "diagnostics", "properties", "hal"},
}
# Third-party headers may appear only in these libraries.
THIRD_PARTY = {"libxml/": "configuration_xml", "Eigen/": "math", "erfa": "math", "FGFDMExec": "jsbsim",
               "initialization/": "jsbsim", "input_output/": "jsbsim", "models/": "jsbsim"}
# JSF++ rules, checked with comments and string literals removed.
FORBIDDEN = {
    r"\bcontinue\s*;": "'continue' is not allowed (AV Rule 190)",
    r"\bgoto\b": "'goto' is not allowed (AV Rule 189)",
    r"\bunion\b": "unions are not allowed (AV Rule 153)",
    r",\s*\.\.\.\s*\)": "no comma folds or variadic arguments (AV Rules 108, 168)",
    r"\b(?:int|short|long|double|unsigned)\b(?!\s*;)": "use fixed-width types (AV Rule 209)",
    r"\bdynamic_cast\b": "dynamic_cast is not allowed (AV Rule 178)",
    r"#\s*pragma\b": "#pragma is not allowed (AV Rule 26)",
    r'#\s*include\s*"': "use <...> for includes (AV Rule 33)",
}
COMMENT_OR_STRING = re.compile(r'//[^\n]*|"(?:\\.|[^"\\\n])*"')
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def check_file(path, layer):
    text = path.read_text(encoding="utf-8")
    code = COMMENT_OR_STRING.sub(lambda m: '""' if m.group().startswith('"') else "", text)
    for pattern, message in FORBIDDEN.items():
        for match in re.finditer(pattern, code):
            yield f"{path}:{code.count(chr(10), 0, match.start()) + 1}: {message}"
    for name in INCLUDE.findall(text):
        if name.startswith("GAF/"):
            target = name.split("/")[1]
            if target != layer and target not in ALLOWED[layer]:
                yield f"{path}: '{layer}' may not include '{name}'"
        for prefix, owner in THIRD_PARTY.items():
            if name.startswith(prefix) and layer != owner:
                yield f"{path}: only '{owner}' may include '{name}'"


def main():
    root = pathlib.Path(sys.argv[1])
    problems = []
    for base in (root / "include" / "GAF", root / "src"):
        for directory in sorted(p for p in base.iterdir() if p.is_dir()):
            if directory.name not in ALLOWED:
                problems.append(f"{directory}: unknown layer; add it to {pathlib.Path(__file__).name}")
                continue
            for path in sorted(directory.rglob("*")):
                if path.suffix in {".h", ".cpp"}:
                    problems.extend(check_file(path, directory.name))
    print("\n".join(problems) or "conventions are met")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
