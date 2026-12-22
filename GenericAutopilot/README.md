# Generic Autopilot Framework

A vehicle-independent C++17 framework for building, configuring, and testing autopilot
software components in simulation. For civilian robotics research and education.

**Status: Phase 1 (requirements and architecture), awaiting approval. There is no implementation yet.**

This is not flight-ready software. It contains no operational control algorithms and issues no
physical actuator commands, and it makes no claim of compliance with, or certification to, any
standard.

| Document | Read it for |
|---|---|
| [Architecture](docs/architecture.md) | Structure, execution model, lifecycle, error handling, risks |
| [Decisions](docs/decisions.md) | Each major choice, its alternatives, and its cost |
| [Interfaces](docs/interfaces.md) | Proposed public C++ API |
| [Requirements](docs/requirements.md) | Requirements, assumptions, and traceability |
| [Coding standard](docs/coding-standard.md) | Rules, enforcement, and JSF++ deviations |
| [Implementation plan](docs/implementation-plan.md) | Phases 2 to 6 and their exit criteria |
