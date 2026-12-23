# Final assessment

State of the framework at the end of the six planned phases, 2026-12-23, updated the same day for the
JSBSim airplane and for vector and attitude properties.

**In short:** the framework does what the brief asked for in simulation. It is suitable for teaching,
research, and software experiments on a desktop computer. It is not suitable for operating a real
vehicle, and nothing here claims otherwise.

## Against the goals of the brief

| Goal | Assessment |
|---|---|
| Independent of vehicle type | Shown for a rover, a multirotor, the tutorial cart, and airplanes simulated by JSBSim, without framework changes. For helicopter, VTOL, and marine vehicles it is a design intention that nobody has tried |
| Configured by XML | Yes, with every problem reported by file and line before anything runs |
| Modular and replaceable parts | Yes. Layer rules are checked on every push |
| Deterministic | Yes in simulation: repeated runs are byte-identical. In real-time mode, timing depends on the desktop system |
| Failures are not hidden | Yes for the failures listed in [verification.md](verification.md), which also names four that nothing detects |
| JSF++ and MISRA ideas | Applied and audited against JSF++, with 16 documented deviations. No formal compliance |
| No operational control | Yes. Controllers are open-loop mocks, and actuators have no command interface |

[requirements.md](requirements.md) gives the evidence for each requirement.

## Known limits

- **One thread, one process.** A component that hangs or corrupts memory takes everything with it.
- **No watchdog and no safe state.** Shutdown stops the software. It does not make a vehicle safe.
- **Coordinate frames of vectors are not checked.** Only an `attitude` has a fixed meaning (D16). Covariances and
  other matrices have no property type.
- **Simple mock vehicles.** They move, but have no forces, wind, or ground contact. Only the optional
  [JSBSim airplane](jsbsim.md) has realistic motion, and it allocates memory while running.
- **Vehicle files describe sensors and actuators, but nothing links them to components.**
- **Loopback is the only communication channel.** There are no serial or network channels.
- **Log files are written by the main thread**, so a slow disk can delay a real-time run.
- **Linux on x86-64 only** has been tried.

## If the work continues

In order of value for research use:

1. A helicopter, VTOL, or marine vehicle, the kinds not tried yet.
2. Wind and turbulence for the JSBSim airplane.
3. Coordinate frames as part of a vector's contract, checked at startup like units.
4. A log writer on its own thread.

Before anything like hardware use, a hazard analysis, process isolation, a watchdog, a qualified toolchain,
and independent review would be needed. That would be a different project.

## Open for the owner

- **DEV-16, DEV-17, and D15** came with JSBSim: exceptions and memory allocation inside the optional adapter,
  and a library under LGPL-2.1. They have not been individually reviewed. Neither has D16, on vectors and attitude.
- **DEV-13 to DEV-15** were accepted without individual comment. They concern naming, line layout, and file
  headers, and can be revisited in [coding-standard.md](coding-standard.md).
