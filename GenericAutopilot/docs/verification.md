# Verification

How the framework was checked, what was found, and what was not checked. This is evidence for a
research tool. It is not a safety assessment, and no compliance is claimed.

## Checks that run on every push

| Check | Covers |
|---|---|
| Four builds: GCC and Clang, release and with address and undefined-behavior sanitizers | Compiler warnings as errors, memory errors, undefined behavior |
| Windows builds with GCC from MSYS2, with its current library versions | That nothing depends on Linux |
| Windows builds with Visual Studio 2022 and 2026, including JSBSim | That a third compiler agrees |
| STM32 example in QEMU, compared with the baselines of helicopter-hold | That the core runs on a microcontroller, without an operating system |
| All tests in each desktop build | See [requirements.md](requirements.md) for what each test shows |
| `regression_baselines` | Results of the simulated example systems against stored files |
| `convention_check` | Layer dependencies and several JSF++ rules |
| `document_check` | Links, quoted code, test names, and the component reference in the documents |
| clang-format, clang-tidy, cppcheck | Style, common mistakes, a second opinion on defects |
| `tools/coverage.sh` | Prints the coverage report. No threshold is enforced |

## Regression baselines

`tests/baselines` holds the events, report, and property values (every 0.5 s) of the simulated example
systems. Text and times must match exactly. Numbers may differ by one part in 10^9, because compilers,
libraries, and processors round differently. Within one build, repeated runs are byte-identical, which
`Application_test.SimulatedRunsAreByteIdentical` checks separately.

When a change is meant to alter results, first explain the difference, then run:

    python3 tools/check_baselines.py build/gcc-release/examples/gaf_run examples/configurations \
        tests/baselines build/baseline-runs --update

## Fault injection

`RandomFaults` builds 500 random systems of 2 to 7 components. Any lifecycle call may fail, and random
operations are requested, valid or not. After every step it checks that:

- each injected failure produced exactly one event;
- a component that is not running never appears to provide valid data;
- a faulted system has shut down every component, exactly once;
- components are only called in the order that the lifecycle allows;
- running does not allocate memory.

Files are also damaged at every byte: configuration, recordings, and, case by case, the schemas.
Each must either load or give a reason.

## Failure modes

| Failure | Noticed by | Response | Test |
|---|---|---|---|
| Component returns an error | Component manager | Outputs invalid, event, then shutdown or isolation | `RandomFaults.*`, `SystemFaults.*` |
| Component reports failed health | Component manager | As above | `Component_manager_test.HealthChangesAreEventsAndFailedIsAFault` |
| Component takes too long | Execution engine, afterwards | Event, optional shutdown | `System_test.OverrunLimitShutsDown` |
| **Component never returns** | **Nothing** | **None. Needs an external watchdog** | None |
| **Component corrupts memory or crashes** | **Nothing. All code shares one process** | **None** | Sanitizers in test builds only |
| Output is not finite or out of range | Property store, host | Last good value kept but marked invalid, event | `Property_store_test.BadWritesKeepTheLastGoodValueAndAreReported`, `Sensor_fault.ImpossibleValuesAreNeverPublished` |
| Source stops writing | Reader's `max-age-ms` | Input is stale, event | `Sensor_fault.FrozenSensorIsNoticedByAge` |
| **Source stops writing and the reader has no `max-age-ms`** | **Nothing** | **Old value still looks valid** | By design. Set `max-age-ms` on inputs that must be fresh |
| Source has a clock that is ahead | Property store | Input is invalid, event | `Sensor_fault.SensorWithAClockThatIsAheadIsNotTrusted` |
| **Plausible but wrong value** | **Nothing** | **None. Needs redundancy or a model, which are out of scope** | None |
| Malformed or damaged configuration | Schemas, validator | Startup refused with file, line, and reason | `Configuration_mistake.*`, `Loader.*`, `UncheckedDescription.*` |
| Damaged message | Receiving component | Component fault | `Library_test.UnreadableMessagesAreFaults` |
| Event queue full | Event queue | Counted, and shown in the report | `EventQueue.OverflowKeepsEarliestAndStaysVisible` |
| Log queue full | Run log | Event, and counted in the report | `System_test.LogProblemsAreEventsAndDoNotStopTheRun` |
| Disk full or directory unusable | Run log | Event, exit code 3. The run continues | `Application_test.FullDiskIsReported` |
| Clock fails | System | Shutdown | `System_test.ClockFailureIsFatal` |
| Out of memory at startup | Standard library | The process ends | Not tested |

Every place in `src` that deliberately discards a returned status was reviewed. Each has a comment, or
writes a property that has no bounds. One was wrong and is listed below.

## Defects found in this phase, all fixed

| Defect | Effect |
|---|---|
| A value with a time in the future counted as fresh | A sensor with a wrong clock could fail unnoticed |
| Settings of a description built in C++ were not checked, only those from XML | A zero event queue ended the program with an assertion, and a negative time budget was accepted |
| A libxml2 error while combining schemas was ignored | Only in theory: no way was found to trigger it |

## Coverage

Measured on 2026-12-23 with `tools/coverage.sh`: **97.6% of lines and 89.6% of branches** in `src`, `include`, and
`examples`. The uncovered lines were read one by one. They are:

- failures of libxml2, ERFA, and file reads that could not be provoked;
- second checks of things that an earlier stage already guarantees;
- the assertion handler, which death tests do run, but in a process whose counts are lost.

Coverage shows which code ran, not that its results were checked. To test the tests, small defects were
put into the code on purpose, for each phase. In Phase 5, 7 of 8 were caught. The eighth removed a
fallback message in a case where another message is already given.

## Not checked

- How the plots look. `plot_run_tests` checks their data; the page itself was looked at in Chromium only.
- Other vehicle kinds than rover, multirotor, boat, helicopter, and the airplanes in [jsbsim.md](jsbsim.md).
- Other platforms than x86-64 Linux and Windows. The STM32 example ran in an emulator only: not on a board, and not
  from STM32CubeIDE. clang-tidy does not check its code.
- On Windows: sanitizers, Clang, and allocations made inside the C++ library's DLL, which the test that
  forbids them while running cannot see there.
- Real-time behavior under load. The desktop clock gives no guarantees.
- Worst-case execution time and stack use.
- MC/DC coverage and a run of Polyspace or another qualified tool.
