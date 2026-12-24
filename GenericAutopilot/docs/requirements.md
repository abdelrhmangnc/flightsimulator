# Requirements and traceability

Status: **accepted 2026-12-22**. "§" refers to sections of the original project brief.

Verification methods: **U** unit test, **I** integration test, **F** fault injection, **G** regression
baseline, **A** automated build or analysis check, **R** review.

## Final status

| Requirement | Status | Evidence |
|---|---|---|
| ARC-1, ARC-5 | Done | `Application_test.VehiclesMove`: four unlike mock vehicles, no framework change between them. Other vehicle kinds are by design only |
| ARC-2, ARC-4 | Done | `convention_check` |
| ARC-3 | Done | Demo, mock, and test components are registered without framework changes |
| COD-1, COD-3, COD-4, COD-5 | Done | Build flags, clang-tidy, `convention_check`, JSF++ audit in `coding-standard.md` |
| COD-2 | Done | `System_test.DoesNotAllocateWhileRunning`, `System_test.LoggingDoesNotAllocateOrAffectResults` (in-memory files) |
| CFG-1, CFG-2, CFG-3 | Done | `Loader.ReadsEveryCategory`, `Application_test.InvalidConfigurationWritesNoLogs` |
| CFG-4 to CFG-7, CFG-9 | Done | `Configuration_mistake.*` (one case per rule), `ResolveParameters.*` |
| CFG-8 | Done | `ExecutionOrder.*` |
| CFG-10 | Done | `Loader.OwnParametersOverrideParameterSets` |
| CFG-11 | Done | libxml2 confined to one library by `convention_check` |
| PRP-1 to PRP-4 | Done | `Property*` tests, `Spatial_test.*`, `Validate.FramesOfConnectedVectorsMustAgree` |
| CMP-1, CMP-2, CMP-3 | Done | `ComponentState.*`, `Component_manager_test.*`, `ComponentRegistry.*`, `PortBinder.*` |
| CMP-4 | Done | `Library_test.*`, `Application_test.SignalsDemoShowsTheFaultAndTheMessage` |
| EXE-1, EXE-2, EXE-4, EXE-5, EXE-6 | Done | `System_test.*`, `ExecutionOrder.*` |
| EXE-3 | Done | `Clocks.*`, `Application_test.RealTimeRunTakesRealTime` |
| CTL-1, CTL-3 | Done | `MockVehicles.*`, `Hosts.*`, `Library_test.*` |
| CTL-2 | Done | Review: actuators have metadata only. Mock controllers are open loop; two teaching controllers close a loop around mock vehicles at the owner's request (D19) |
| HAL-1, HAL-2 | Done | `Clocks.*`, `LoopbackChannel.*`, `PersistentStores.*`, `OutputDirectory.*`, `DescribedActuators.*`, `Replay.*` |
| SAF-1, SAF-3, SAF-5 | Done | `SystemFaults.*`, `SystemState.*`, `Component_manager_test.*`, `Application_test.FatalFaultIsReported` |
| SAF-2, SAF-4 | Done | `Property_store_test.*`, `EventQueue.*`, `Sensor_fault.*`, `Application_test.RejectedNumberDoesNotStopTheRun` |
| SAF-6 | Done | `RandomFaults.*`, `Sensor_fault.*`, `UncheckedDescription.*`, and the review in [verification.md](verification.md), which also lists failures that nothing detects |
| SIM-1 | Done | `Application_test.SimulatedRunsAreByteIdentical`, `regression_baselines` |
| SIM-2, SIM-3 | Done | `Replay.*`, `Recording_mistake.*`, `Library_test.VehicleLoopRepeatsAfterReset`, `convention_check`; optional build: `Jsbsim.*` |
| TST-1 | Done | Unit, integration, configuration, lifecycle, scheduler, fault, numerical, and regression tests exist |
| MTH-1 to MTH-3 | Done | `Rotation.*`, `Turntable_example.*`, `Geodesy.*`, `LinearAlgebra.*`, `Math.DoesNotAllocate` |
| LOG-1, LOG-2, LOG-3 | Done | `Run_log_test.*`, `Application_test.*` |
| LOG-4 | Done | `Run_log_test.DoesNotAllocateWhileRunning`. File writes happen after the components, and may block ([logging.md](logging.md)) |
| BLD-1, BLD-2, BLD-3 | Done | CMake presets, CI workflow |
| DOC-1 | Done | [Developer guide](developer-guide.md), references, and [assessment](assessment.md), checked by `document_check` |

## Architecture (§3, §8)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| ARC-1 | Core framework is vehicle-independent; vehicle behavior comes from configuration and components | 4 | I, A |
| ARC-2 | Layered targets with enforced dependency direction | 2 | A |
| ARC-3 | New components need no change to the core | 3 | I |
| ARC-4 | No dependency on OS, hardware, protocol, or simulator in framework targets | 2 | A |
| ARC-5 | Works with fixed-wing, multirotor, helicopter, VTOL, ground, marine, and future vehicles | 4 | I (four mocks), R |

## Coding (§2)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| COD-1 | C++17; JSF++ followed where applicable; deviations recorded | 2 | A, R |
| COD-2 | No heap allocation while running | 3 | U, I |
| COD-3 | No recursion, no exceptions in framework code, no mutable globals | 2 | A, R |
| COD-4 | Strict warnings as errors on GCC and Clang, with no suppression to hide defects | 2 | A |
| COD-5 | Strong types, explicit units, const-correctness, explicit ownership | 2 | A, R |

## Configuration (§4)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| CFG-1 | XML covers vehicles, components, parameters, ports, properties, rates, dependencies, simulation, sensors, actuators, logging, communication, and diagnostics | 2, 4 | U |
| CFG-2 | One XSD per category, with versioning | 2 | U |
| CFG-3 | Validation completes before initialization | 2 | U, I |
| CFG-4 | Detects missing or invalid parameters and bounds violations | 2 | U |
| CFG-5 | Detects duplicate component ids | 2 | U |
| CFG-6 | Detects incompatible types and units | 2 | U |
| CFG-7 | Detects unresolved property references | 2 | U |
| CFG-8 | Rejects invalid dependency graphs | 2, 3 | U |
| CFG-9 | Errors name the file, line, and problem | 2 | U |
| CFG-10 | Supports reusable sections | 2 | U |
| CFG-11 | No XML parsing during execution | 2 | A |

## Properties (§5)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| PRP-1 | Centralized, typed, hierarchical properties | 2 | U |
| PRP-2 | Metadata: type, unit, default, range, access, timestamp, validity, source | 2 | U |
| PRP-3 | References resolved at initialization | 2 | U |
| PRP-4 | Type-safe access and a single defined owner | 2 | U |

## Components (§6)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| CMP-1 | Lifecycle: configure, initialize, reset, execute, enable, disable, shutdown, report | 3 | U |
| CMP-2 | Parameters, inputs, outputs, and diagnostics exposed in a standard form | 3 | U |
| CMP-3 | Registry and factory | 3 | U |
| CMP-4 | Non-flight demonstration components | 4 | I |

## Execution (§7)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| EXE-1 | Periodic execution at multiple rates | 3 | U |
| EXE-2 | Explicit order and dependency management | 3 | U |
| EXE-3 | Simulation time and wall-clock time | 3, 4 | U, I |
| EXE-4 | Execution time measurement, deadline monitoring, overrun detection | 3 | U, F |
| EXE-5 | Controlled initialization and shutdown | 3 | U, F |
| EXE-6 | Single-threaded, with alternative backends possible later | 3 | R |

## Controllers and vehicles (§8)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| CTL-1 | Abstract controller and vehicle interfaces | 3, 4 | I |
| CTL-2 | No operational control laws or physical actuator commands | all | R |
| CTL-3 | Mock controllers and vehicles | 4 | I |

## Hardware abstraction (§9)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| HAL-1 | Interfaces for time, sensors, actuator metadata, communication, files, storage, diagnostics | 2, 4 | U |
| HAL-2 | Mock and desktop implementations | 4 | U, I |

## Safety and diagnostics (§10)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| SAF-1 | Detects initialization and configuration failures | 2, 3 | U, F |
| SAF-2 | Detects invalid numbers and stale data | 2 | U, F |
| SAF-3 | Component health reporting and error propagation | 3 | U, F |
| SAF-4 | Diagnostic event recording | 2 | U |
| SAF-5 | Explicit lifecycle states and valid transitions | 3 | U |
| SAF-6 | No failure is silently ignored | all | F, R |

## Simulation and test (§11)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| SIM-1 | Deterministic clocks and reproducible runs | 4, 5 | G |
| SIM-2 | Mock sensors and recorded data replay | 4 | U, I |
| SIM-3 | Simulation adapters are independent modules | 4 | A |
| TST-1 | Unit, integration, configuration, lifecycle, scheduler, fault, numerical, and regression tests | 2 to 5 | R |

## Mathematics (added by request, 2026-12-22)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| MTH-1 | Aerospace mathematics comes from established libraries, not new code | 2 | R |
| MTH-2 | Fixed-size algebra, attitude, and WGS84 conversions with no heap use while running | 2 | U |
| MTH-3 | Rotation direction and frames are explicit, and solver failures are reported as a `Status` | 2 | U |

## Logging (§12)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| LOG-1 | Severity levels and timestamped events | 2, 4 | U |
| LOG-2 | Records selected properties, component status, and timing | 4 | U, I |
| LOG-3 | CSV export, diagnostic reports, configuration snapshots | 4 | I, G |
| LOG-4 | No uncontrolled blocking or allocation in time-critical code | 4 | U, I |

## Build and documentation (§13, §14)

| ID | Requirement | Phase | Verified by |
|---|---|---|---|
| BLD-1 | Target-based CMake; GCC and Clang on Linux, GCC and Visual Studio on Windows, GCC for STM32F4 | 2 | A |
| BLD-2 | Static analysis, sanitizers, formatting, automated tests | 2 | A |
| BLD-3 | Few dependencies, each justified | 1 | R |
| DOC-1 | Documentation set, diagrams, decision record, and `CLAUDE.md` | 1 to 6 | R |

## Ambiguities and the assumptions made

| # | Ambiguity in the brief | Assumption |
|---|---|---|
| 1 | "GenericAutopilot" as repository or directory | A directory in this repository; `Eureka` is left alone |
| 2 | JSF++ targets C++98, but C++17 is required | JSF++ intent is followed; C++17 differences are recorded as deviations |
| 3 | "Avoid unnecessary dynamic memory during runtime" | None at all between start and shutdown, but allowed during startup |
| 4 | Whether data moves within a tick or between ticks | Within a tick, unless an input is marked delayed |
| 5 | What happens after an overrun | Record it and slip; optional shutdown threshold |
| 6 | What "controlled shutdown" means for a moving vehicle | Orderly software stop only; vehicle safe states are out of scope |
| 7 | "Deterministic" | Same binary, configuration, and inputs give identical simulated output; not a bound on real-time latency |
| 8 | "Flight controller" interfaces against excluded control algorithms | Interfaces and mocks only; demands are abstract |
| 9 | Whether properties can be changed from outside while running | Only those marked for external writes, applied at the start of a tick |
| 10 | "Communication settings" with no protocol named | Byte-channel interface and an in-memory loopback; no protocol |
| 11 | License | Not stated in the brief; the owner chose MIT on 2026-12-23 |
