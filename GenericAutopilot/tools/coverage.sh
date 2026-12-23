#!/bin/sh
# Builds with instrumentation, runs all tests, and prints line and branch coverage per file.
# Lines that no test reached are written to build/coverage/uncovered.txt.
# Death tests run in a child process that aborts, so the lines they reach are not counted.
set -eu
cd "$(dirname "$0")/.."
find_tool() { command -v "$1-18" || command -v "$1"; }
profdata=$(find_tool llvm-profdata)
cov=$(find_tool llvm-cov)

cmake --preset coverage > /dev/null
cmake --build --preset coverage > build/coverage/build.log || { cat build/coverage/build.log; exit 1; }
rm -rf build/coverage/profiles
ctest --preset coverage -j 4 > build/coverage/test.log || { cat build/coverage/test.log; exit 1; }
"$profdata" merge -sparse build/coverage/profiles/*.profraw -o build/coverage/all.profdata

# llvm-cov takes the first program without an option.
objects=build/coverage/examples/gaf_run
for test in build/coverage/tests/*_tests; do objects="$objects -object $test"; done
# shellcheck disable=SC2086 # the list must be split into words
"$cov" report $objects -instr-profile build/coverage/all.profdata src include examples \
    -show-region-summary=false
# shellcheck disable=SC2086
"$cov" show $objects -instr-profile build/coverage/all.profdata src include examples \
    -show-instantiations=false | awk '/^\/.*:$/ { file = $0 } /^ *[0-9]+\| *0\|/ { print file $0 }' > build/coverage/uncovered.txt
