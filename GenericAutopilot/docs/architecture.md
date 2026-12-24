# Architecture

Status: **accepted 2026-12-22**. All phases are
implemented; see [requirements.md](requirements.md) for the evidence. Reasons and alternatives are in [decisions.md](decisions.md)
(cited as D1 to D21), and the C++ API is in [interfaces.md](interfaces.md).

## 1. Summary

An application starts by loading XML into plain C++ data, checking it completely, and building
an immutable execution plan. After that it runs a fixed list of components in a fixed order on
one thread, with no XML, string lookups, heap allocation, or exceptions. Components exchange
data only through typed properties. Vehicles, controllers, sensors, and clocks sit behind
interfaces and are chosen where the application is assembled.

## 2. Layers and build targets

An arrow means "depends on". Each box is a CMake target. All public headers
share one include root, so `tools/check_conventions.py` also checks every include against this diagram.

```mermaid
flowchart TD
    app[examples / applications] --> runtime
    app --> demo[demo components]
    app --> sim[simulation]
    app -.-> jsb["jsbsim (optional)"]
    app --> desktop[desktop HAL]
    app --> xml[configuration_xml]
    runtime --> scheduler
    runtime --> logging
    scheduler --> components
    components --> configuration
    configuration --> interfaces
    xml --> configuration
    xml -.-> libxml2[(libxml2, private)]
    demo --> components
    demo --> math
    math --> core
    math -.-> mathlibs[(Eigen, ERFA)]
    sim --> components
    jsb --> components
    jsb --> math
    jsb -.-> jsbsim[(JSBSim, private)]
    desktop --> hal
    logging --> hal
    scheduler --> hal
    components --> hal
    interfaces --> hal
    hal --> properties
    properties --> diagnostics
    diagnostics --> core
```

| Target | Responsibility | Must not |
|---|---|---|
| `core` | Status, time, units, ids, views | Depend on anything but the standard library |
| `diagnostics` | Event records, bounded queue, counters | Perform I/O |
| `properties` | Typed storage, metadata, ownership, ports | Know about components or XML |
| `hal` | Interfaces to time, files, sensors, channels, storage | Contain platform code |
| `interfaces` | `Component`, `Controller`, `Vehicle_adapter`, descriptors | Contain behavior |
| `configuration` | Plain-data model and semantic validation | Mention any XML type |
| `configuration_xml` | Parsing and XSD validation | Be linked by anything except applications and tests |
| `components` | Registry, lifecycle state, fault policy, host components | Decide execution order |
| `scheduler` | Building and executing the plan, timing | Know concrete component types |
| `logging` | Recording properties and events as CSV | Write files during component execution |
| `runtime` | `System` facade, system lifecycle, end-of-run reports | Name a concrete component, vehicle, or platform |
| `demo` | Example components, unrelated to flight | Be depended on by framework code |
| `math` | Vectors, matrices, attitude, and Earth geometry over Eigen and ERFA (D14) | Be used by framework targets |
| `jsbsim` (optional) | Airplanes simulated by JSBSim ([jsbsim.md](jsbsim.md)) | Let an exception or a JSBSim type out |
| `simulation`, desktop HAL | Mock and desktop implementations | Be depended on by framework code |

These map onto the requested `src/` directories, plus `src/runtime/` for the facade, `src/math/`, and `src/desktop/`.
`load_configuration` belongs to `configuration_xml`; the application calls it and passes the
resulting `System_description` to `System`. Mermaid class detail for the central types:

```mermaid
classDiagram
    class System
    class Execution_engine
    class Component_manager
    class Property_store
    class Component { <<interface>> }
    class Controller { <<interface>> }
    class Vehicle_adapter { <<interface>> }
    System *-- Property_store
    System *-- Component_manager
    System *-- Execution_engine
    Execution_engine --> Execution_plan
    Execution_engine --> Component_manager
    Component_manager *-- "1..*" Component
    Component_registry ..> Component : creates
    Component <|-- Controller_host
    Component <|-- Vehicle_host
    Component <|-- Sensor_host
    Controller_host *-- Controller
    Vehicle_host *-- Vehicle_adapter
    Sensor_host --> Sensor_provider
    Component o-- "0..*" Input_port
    Component o-- "0..*" Output_port
```

`System` owns the property store and the components. It destroys components first, so ports never
outlive their storage. HAL services are owned by the application and must outlive `System`.

## 3. Startup and data flow

```mermaid
sequenceDiagram
    participant A as Application
    participant C as Configuration
    participant S as System
    participant P as Property store
    participant K as Components
    A->>C: load (parse, XSD, semantic checks)
    C-->>A: description, or a report of every issue
    A->>S: configure
    S->>P: define all properties, seal
    S->>K: create, configure, bind ports
    S->>S: build execution plan
    A->>S: initialize
    S->>K: initialize in plan order
    A->>S: start, then run
    loop each base tick
        S->>P: begin tick (latch delayed inputs, apply external writes)
        S->>K: execute due components in plan order
        S->>S: check timing, drain event and log queues
    end
    A->>S: shut down
    S->>K: disable and shut down in reverse order
```

If `initialize` fails partway, the components already initialized are shut down in reverse order
and the system moves to `faulted`.

## 4. Lifecycles

```mermaid
stateDiagram-v2
    [*] --> created
    created --> configured: configure
    configured --> initialized: initialize
    initialized --> running: start
    running --> paused: pause
    paused --> running: start
    paused --> initialized: reset
    created --> faulted: failure
    configured --> faulted: failure
    initialized --> faulted: failure
    running --> faulted: fatal fault
    initialized --> shut_down: shut down
    running --> shut_down: shut down
    paused --> shut_down: shut down
    faulted --> shut_down: shut down
    configured --> shut_down: shut down
    shut_down --> [*]
```

Component states:

| From | Operation | To |
|---|---|---|
| created | configure | configured |
| configured | initialize | initialized |
| initialized | enable | enabled |
| enabled | disable | initialized |
| initialized, faulted | reset | initialized |
| any except shut_down | failed operation | faulted |
| any | shutdown | shut_down |

Any other request returns `invalid_state`, changes nothing, and records an event. The component
manager holds the state, so component authors cannot get transitions wrong. Health (healthy,
degraded, failed) is reported separately from lifecycle state.

## 5. Execution model

- **Time is computed from the tick count.** The base rate is a whole number of hertz and
  `time = tick * 1e9 / rate` in integer arithmetic. There is no accumulated rounding error.
- **Every component rate divides the base rate exactly.** Otherwise configuration is rejected.
  A component runs when `tick % divider == phase`.
- **Order comes from data flow.** A component that reads a property runs after the one that
  writes it, in the same tick. `<after ref="..."/>` adds explicit constraints. Ties are broken
  by declaration order, so one configuration always yields one order.
- **Loops must be explicit.** A dependency cycle is rejected and the report names the components
  in it. Marking an input `delayed="true"` breaks the loop: it reads the value latched at the
  start of the tick, whatever the execution order (D5).
- **Timing is measured, not enforced.** A single thread cannot preempt a component. An overrun is
  detected after the component returns, and a component that never returns is not detected at all.
  Real hardware would need an external watchdog.
- **Late ticks slip.** In wall-clock mode, if a tick finishes late, the next starts immediately and
  the schedule shifts by the lateness. No tick is skipped or run in a burst, and the slip is
  recorded. This suits desktop simulation and must be revisited before any hardware use (D6).
- **Timing data cannot affect results.** Execution cost comes from a separate stopwatch, is not
  readable by components, and is logged to a separate file. Simulated runs can therefore be
  compared byte for byte.

### Behavior worth knowing

- An error during `initialize` always stops the system, whatever the component's fault policy. The
  policy applies from `start` onward.
- After an unrecoverable fault, `System` shuts the components down itself, in reverse order.
- An isolated component stays off until the system is paused and reset.
- `reset` restores every initial value, and a simulated run then repeats exactly.
- `max-deadline-overruns` is the one setting that lets timing affect a simulated run, because it stops
  it. Leave it unset for reproducible simulation.
- The framework publishes `/simulation/time`, `/simulation/tick`, `/simulation/status`,
  `/diagnostics/error-count`, and `/components/<id>/status`. It publishes no timing measurements.

## 6. Property system

- Paths are absolute and lowercase, for example `/sensors/imu/status`.
- Types are `bool`, `int32`, `uint32`, `int64`, `float64`, 63-character text, `vector3`, and
  `attitude`, a unit quaternion from body to north-east-down (D16). A vector or attitude has one
  timestamp and one quality. The coordinate frame of a `vector3` is checked at startup (D17).
- Every property has exactly one writer. A second writer is a configuration error.
- Paths are resolved once at startup into ports. Reading a port is a pointer dereference.
- Every read returns value, timestamp, and quality (`never_written`, `valid`, `stale`, `invalid`).
  Staleness is judged by the reader, because different readers tolerate different ages.
- Writing a non-finite or out-of-range value keeps the last good value but marks the property
  invalid. Consumers can hold the old value, but cannot mistake it for a good one.
- Units must match exactly between a port and a property. Nothing is converted at run time.

## 7. Configuration

The root file lists the others. Each category has its own XSD, and all share `common.xsd`:
`system`, `vehicle`, `properties`, `components`, `simulation`, `logging`, `diagnostics`,
`communication`. Sensor and actuator metadata belong to `vehicle`.

```xml
<components schema-version="1.0">
  <parameter-set id="slow-filter">
    <parameter name="time-constant" value="500" unit="ms"/>
  </parameter-set>
  <component id="smoother" type="demo.low-pass" rate-hz="50" budget-us="200"
             on-fault="isolate-component">
    <use-parameters ref="slow-filter"/>
    <input  port="signal" property="/demo/raw" max-age-ms="100"/>
    <output port="result" property="/demo/smooth"/>
  </component>
</components>
```

| Stage | Catches |
|---|---|
| 1. Parse | Malformed XML, any DTD, files outside the configuration directory |
| 2. XSD | Wrong structure, missing attributes, malformed values, duplicate ids within a file, wrong schema version |
| 3. Semantic | Duplicate ids across files, unknown component types and parameters, parameter bounds, type and unit mismatches, unresolved or doubly written properties, bad rates, dependency cycles |

Stages 2 and 3 report every issue they find, each with file and line. Parameters may use any known
unit of the right dimension and are converted to SI on load. Documents with a DTD are rejected
before validation, which removes entity-based attacks and avoids a leak seen in libxml2.

## 8. Errors, faults, and diagnostics

| Situation | Response |
|---|---|
| Invalid configuration | Startup refused, with a full report |
| Component returns an error | Component becomes `faulted` and its outputs are invalidated. Its `on-fault` policy then applies: shut the system down (default) or isolate the component |
| Bad numeric output | Write rejected, property marked invalid, event recorded |
| Input stale or invalid | Event recorded on each change, and the component sees the quality on read |
| Budget or tick overrun | Event and counter, with an optional shutdown threshold |
| Event or log queue full | Record dropped, and the number dropped is reported |
| Programming error (broken precondition) | Assertion in checked builds |

Events go into a queue allocated at startup. Per-code counters are always exact, even when
records are dropped. "Controlled shutdown" means stopping the software in order. It does **not**
put a moving vehicle into a safe state, which would need a separate design.

## 9. Logging

File formats are in [logging.md](logging.md). At the end of a tick, selected properties are copied into a preallocated queue. The queue is then
drained to CSV on the same thread, after all components have run. File writes can still make a tick
late in wall-clock mode, which is recorded as slip. Moving the drain to another thread
needs no component change. Each run also writes a snapshot containing the resolved configuration,
the execution order, and hashes of the input files.

## 10. Controllers, vehicles, and simulation

`Controller` and `Vehicle_adapter` see named numeric channels, not properties or the scheduler, so
they can be developed and tested alone. Host components connect channels to properties. Adding a
new vehicle or controller therefore means implementing one interface and registering it.

Controllers produce abstract demands. Only two teaching controllers for the mock vehicles close a loop (D19). Actuator interfaces expose metadata only and have no command
method, which keeps physical actuation out of scope by construction. An external simulator is
another `Vehicle_adapter`, as [jsbsim.md](jsbsim.md) shows, so there is no separate simulator interface to keep in step with it.

## 11. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| libxml2 parses untrusted-style input in C and has a history of security fixes | Memory errors at startup | Isolated in one target; network and DTDs disabled; sanitizer and malformed-file tests |
| Floating-point results differ between compilers and CPUs | Regression baselines fail | Exact comparison only within one toolchain, tolerances across toolchains; no fast-math |
| Channel interface is too narrow for some vehicles | Interface change later | Keep hosts thin; exercise it with at least two dissimilar mock vehicles in Phase 4 |
| Standard library may allocate unexpectedly at run time | Non-deterministic timing | Tests fail on any allocation while running |
| Rotation conventions get mixed up | Wrong attitude with no error | Rotation types name both frames; tests compare Eigen and ERFA (D14) |
| Scope is large for one release | Shallow subsystems | Phase exit criteria; report unfinished items in the traceability table |
| Framework is mistaken for flight-ready software | Unsafe use | Scope statement in the README; no command interface |

## 12. What was checked in Phase 1

Throwaway experiments on Ubuntu 24.04 with GCC 13.3, Clang 18, and libxml2 2.9.14. None are committed.

| Question | Result |
|---|---|
| Are the proposed interfaces valid C++17? | Yes. Syntax-checked by both compilers with strict warnings as errors and `-fno-exceptions`. Behavior is not tested |
| Can libxml2 report several XSD errors with line numbers? | Yes. Duplicate id, bad pattern, bad number, and missing attribute were all reported in one run |
| Does it work with `-fno-exceptions` and GoogleTest? | Yes, on GCC. The Clang experiment did not include GoogleTest |
| Is it clean under address and undefined-behavior sanitizers? | Yes for valid and invalid files on both compilers. A file containing an entity reference leaked 152 bytes, hence the DTD rule |
| Does computing time from ticks matter? | Yes. At 600 Hz, adding a truncated nanosecond period loses 34.56 ms in 24 hours. The proposed formula is exact there |
| Do Eigen 3.4.0 and ERFA 2.0.1 meet the constraints? | Yes, on both compilers, with sanitizers and with `-O2`. No heap allocation in a quaternion rotation, a 6x6 Cholesky solve, and a WGS84 round trip (height error under 1 nm). Builds with `-fno-exceptions` |
| Do they agree on rotations? | Only after a transpose, hence the convention rule in D14 |

The development container also needed `libxml2-dev`, `libgtest-dev`, `libeigen3-dev`, `liberfa-dev`, and `libclang-rt-18-dev`.

## 13. Extension points

Multithreaded backend using the plan's precedence list; further simulator adapters; plugin
loading; generated configuration for targets without XML; hardware HALs.
None are built until needed.
