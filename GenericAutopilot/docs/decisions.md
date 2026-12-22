# Architecture decision record

All entries are **proposed** (2026-12-22). Approved entries become **accepted**. Later changes add a
new entry that supersedes the old one, rather than rewriting it.

## D1. New directory, leaving `Eureka` alone
The framework lives in `GenericAutopilot/`. `Eureka` is not reused or modified.
- **Why:** `Eureka` does not compile with GCC or Clang. Its `_ALLOCATOR_H` include guard is the one
  libstdc++ uses, so its allocator disappears whenever `<memory>` or `<iostream>` comes first. It
  also has defects, including `Array::get` indexing by row count instead of column count,
  `transpose` copying without transposing, and an allocator that ignores its own overflow.
- **Alternative:** repair and reuse it. That is a separate project, and the framework needs no
  matrix library yet.
- **Kept from it:** the JSF++ naming style.

## D2. libxml2 for XML and XSD
- **Why:** XSD validation is required. libxml2 provides it, does not use exceptions, and is widely packaged.
- **Alternatives:** Xerces-C++ also validates XSD, but uses exceptions and is much larger. pugixml and
  TinyXML-2 have no XSD support. Writing a validator is not justified.
- **Cost:** a C dependency with manual ownership, wrapped in one source directory. XSD 1.0 only, so
  cross-references are checked in C++.

## D3. No exceptions in framework code
Framework targets build with `-fno-exceptions` and return `Status` or `Result`.
- **Why:** the requirement is no uncontrolled exceptions in runtime code, and JSF++ prohibits them (AV Rule 208).
- **Alternative:** exceptions during startup only. This gives shorter startup code but two error styles.
- **Cost:** more explicit checks. Running out of memory at startup terminates the program. Tests are
  built with exceptions enabled because GoogleTest is.

## D4. Allocate during startup, never while running
This is what AV Rule 206 requires. Standard containers are allowed until the system is `initialized`. After that, any allocation fails a test.
- **Alternative:** fixed-capacity containers everywhere. This forces arbitrary limits on
  configuration size for no benefit at startup.

## D5. Values are visible immediately, and feedback is declared
A reader sees what its producer wrote earlier in the same tick. Loops need `delayed="true"`.
- **Alternative:** publish all outputs at the end of each tick. Order would not matter, but a chain
  of N components would add N ticks of hidden delay.
- **Cost:** execution order matters, so it is computed, recorded in the snapshot, and tested.

## D6. Late ticks slip rather than skip
- **Alternatives:** skipping ticks would make slow components miss their turn. Catching up runs
  bursts just when the system is overloaded.
- **Cost:** framework time falls behind wall time after an overrun. This is recorded, but is not
  acceptable for hardware, so a hardware backend needs a new decision.

## D7. Integer time derived from the tick count
- **Alternative:** accumulate a floating-point or nanosecond step. Rates such as 600 Hz drift.
- **Cost:** component rates must divide the base rate. Rates below 1 Hz are not supported at first.

## D8. Explicit component registration
Applications call a function such as `register_demo_components(registry)`.
- **Alternative:** self-registering static objects. They need mutable globals, depend on
  initialization order, and can be silently dropped when linked from a static library.
- **Cost:** adding a component type changes one line in the application, never in the framework.

## D9. Units are checked at startup, not in the C++ type system
Time and ids have distinct C++ types. Physical values are `float64` plus unit metadata.
- **Alternative:** a compile-time units library. Connections come from XML, so the check must exist
  at startup anyway, and the libraries add a large dependency.
- **Cost:** a unit mistake inside one component is not caught by the compiler.

## D10. Lifecycle state belongs to the manager
- **Alternative:** a base class that implements the state machine. Derived classes can bypass it,
  and every component inherits framework state.

## D11. One interface for mock vehicles and external simulators
- **Alternative:** a separate `Simulation_adapter`. It would have the same operations as `Vehicle_adapter`.

## D12. The execution plan is the backend boundary
The plan is immutable data and the engine interprets it. There is no abstract backend class yet.
- **Why:** an interface with one implementation would be a guess. The plan already carries the
  precedence a parallel backend needs.

## D13. GoogleTest for tests, both dependencies from system packages
- **Alternatives:** Catch2 and doctest are also suitable. GoogleTest has fixtures, parameterized
  tests, and death tests, and is packaged everywhere.
- **Why system packages:** nothing is vendored or downloaded during a build.
- **Cost:** versions vary by distribution, so CMake states a minimum and CI records what it used.
