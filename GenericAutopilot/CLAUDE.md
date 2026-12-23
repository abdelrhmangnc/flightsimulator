# Generic Autopilot Framework: project instructions

C++17 framework for simulating and testing autopilot software components. Civilian research and
education only.

## Scope limits
- No operational control laws, flight-ready control loops, or physical actuator commands. Use mocks.
  The only closed loops are the teaching controllers for mock vehicles (D19). Others need the owner's consent.
- Do not claim compliance or certification.
- `../Eureka` is separate legacy code. Do not modify or reuse it.

## Where things are
- `docs/decisions.md`: accepted decisions. To change one, add a new entry that supersedes it.
- `docs/requirements.md`: update the status and tests when a requirement is implemented.
- `docs/developer-guide.md`: how to add a component. Its code blocks are checked against the files.
- `docs/assessment.md`: known limits and possible next steps. All planned phases are complete.
- `docs/coding-standard.md`: rules and approved deviations. A new deviation needs approval.

## Architecture rules
- Layers may include only what `tools/check_conventions.py` allows. libxml2 stays in
  `configuration_xml`; Eigen and ERFA stay in `math`; JSBSim stays in the optional `jsbsim`.
- No heap allocation, blocking, or string lookup while the system runs. Startup may allocate.
- Framework code reports failure with `Status` or `Result`, never exceptions. `GAF_ASSERT` is only
  for programming errors, never for bad input.
- Never ignore a failure silently: return it, report it, or record an event.
- Stored values are SI. Time is integer nanoseconds derived from the tick count.
- Execution timing must never influence simulated results.

## Conventions
- JSF++ naming: `Property_store`, `find_unit`, lowercase constants, uppercase acronyms (`HAL`).
- `#ifndef` guards, `<...>` includes, no `continue`, signed arithmetic except container sizes.
- Comments explain why. Each file starts with a short purpose comment, which also names any
  "shall" deviation the file uses.

## Build and check
    cmake --preset gcc-sanitize && cmake --build --preset gcc-sanitize && ctest --preset gcc-sanitize
Presets: `gcc-release`, `clang-release`, `gcc-sanitize`, `clang-sanitize`. All four must pass, and `jsbsim`
(downloads JSBSim) after changes to vehicles or the adapter. Then:
    find include src tests examples -name '*.h' -o -name '*.cpp' | xargs clang-format -i
    find src examples -name "*.cpp" -not -path "src/jsbsim/*" | xargs -P4 -n1 clang-tidy -p build/clang-release --quiet
    cppcheck --std=c++17 --enable=warning,performance,portability --inline-suppr --error-exitcode=1 -I include -I examples src examples --quiet
`tools/coverage.sh` prints coverage. If `regression_baselines` fails, find out why before updating the
baselines (`docs/verification.md`).
After changing a component contract, run
`python3 tools/check_documents.py . build/gcc-release/examples/gaf_run --update`.
Packages (Ubuntu 24.04): ninja-build cppcheck llvm clang libclang-rt-18-dev libxml2-dev libeigen3-dev liberfa-dev libgtest-dev
