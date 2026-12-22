# Generic Autopilot Framework

A vehicle-independent C++17 framework for building, configuring, and testing autopilot
software components in simulation. For civilian robotics research and education.

**Status: Phase 3 of 6.** The framework loads and checks a configuration and runs its components on a
schedule, with fault handling. Real clocks, demonstration components, simulated vehicles, and log files
are Phase 4, so there is no runnable application yet.

This is not flight-ready software. It contains no operational control algorithms and issues no
physical actuator commands, and it makes no claim of compliance with, or certification to, any
standard.

| Document | Read it for |
|---|---|
| [Architecture](docs/architecture.md) | Structure, execution model, lifecycle, error handling, risks |
| [Decisions](docs/decisions.md) | Each major choice, its alternatives, and its cost |
| [Interfaces](docs/interfaces.md) | Public C++ API, implemented and proposed |
| [Configuration reference](docs/configuration-reference.md) | XML files and rules |
| [Requirements](docs/requirements.md) | Requirements, assumptions, and traceability |
| [Coding standard](docs/coding-standard.md) | Rules, enforcement, and JSF++ deviations |
| [Implementation plan](docs/implementation-plan.md) | Phases 2 to 6 and their exit criteria |

## Build

On Ubuntu 24.04, with GCC 13 or Clang 18:

    sudo apt-get install cmake ninja-build g++ libxml2-dev libeigen3-dev liberfa-dev libgtest-dev
    cmake --preset gcc-release
    cmake --build --preset gcc-release
    ctest --preset gcc-release

Dependencies: libxml2 (XML and XSD), Eigen and ERFA (math), GoogleTest (tests only).
