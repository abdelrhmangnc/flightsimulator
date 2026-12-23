# Implementation plan

Each phase ends with a working build on GCC and Clang, passing tests, an updated traceability
table, and a list of anything unfinished. Work stopped for review
between phases up to Phase 4. On 2026-12-23 the owner asked for the rest to be done without waiting.

**All phases are complete.** [assessment.md](assessment.md) gives the result.

| Step | Delivers | Exit criteria |
|---|---|---|
| **2a** Build | CMake targets and presets, warnings as errors, sanitizer presets, clang-format, clang-tidy, CI, `CLAUDE.md` | Empty library and one test build cleanly in every preset |
| **2b** Core | Status, time, units, ids, views | Unit tests, including time at very large tick counts |
| **2b-math** Math | Wrapper over Eigen and ERFA | Eigen and ERFA cross-checked; singular matrices and bad ellipsoids return errors; no allocation |
| **2c** Diagnostics | Event queue and counters | Overflow is counted and reported |
| **2d** Properties | Store, ports, metadata, ownership | Second writer, wrong type, wrong unit, NaN, and range cases are tested |
| **2e** Configuration | Data model, XSDs, loader, semantic checks | At least one invalid file per rule, asserting file, line, and code |
| **3a** Components | Registry, manager, fault policy | Every valid and invalid transition is tested |
| **3b** Execution | Plan builder and engine | Order, multi-rate, cycles, delayed inputs, overrun, and slip are tested with fake clocks |
| **3c** Runtime | `System` facade | Partial-initialization rollback is tested, and no allocation occurs while running |
| **4a** Simulation | Clocks, mock sensors, replay, two dissimilar mock vehicles, mock controller | Hosts work without framework changes |
| **4b** Logging | Recorder, CSV, reports, snapshot | Queue overflow is visible; output is stable |
| **4c** Demos | XML-configured example applications | Switching vehicle needs only a configuration change |
| **5** Verification | Fault injection, regression baselines, static analysis, coverage report | Repeated runs are byte-identical; deviations reviewed |
| **6** Documentation | Developer guide, configuration and property references, final assessment | A new component can be added by following the guide |

The static configuration checks that need component descriptors are written in 2e against test
descriptors, so the descriptor types from section 4 of the interface document move into 2e.

Demonstration components are deliberately simple and unrelated to flight: a signal generator, a
low-pass filter, a counter, and a fault injector.
