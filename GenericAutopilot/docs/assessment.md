# Final assessment

State of the framework at the end of the six planned phases, 2026-12-23, updated the same day for the
JSBSim airplane, vector and attitude properties and their frames, the boat, the helicopter, the
Windows build, and the teaching controllers.

**In short:** the framework does what the brief asked for in simulation. It is suitable for teaching,
research, and software experiments on a desktop computer. It is not suitable for operating a real
vehicle, and nothing here claims otherwise.

## Against the goals of the brief

| Goal | Assessment |
|---|---|
| Independent of vehicle type | Shown for a rover, a multirotor, a boat, a helicopter, the tutorial cart, and airplanes simulated by JSBSim, without framework changes. For VTOL vehicles it is a design intention that nobody has tried |
| Configured by XML | Yes, with every problem reported by file and line before anything runs |
| Modular and replaceable parts | Yes. Layer rules are checked on every push |
| Deterministic | Yes in simulation: repeated runs are byte-identical. In real-time mode, timing depends on the desktop system |
| Failures are not hidden | Yes for the failures listed in [verification.md](verification.md), which also names four that nothing detects |
| JSF++ and MISRA ideas | Applied and audited against JSF++, with 17 documented deviations. No formal compliance |
| No operational control | Yes. Controllers are open-loop mocks, except two teaching controllers for the mock vehicles (D19). Actuators have no command interface |

[requirements.md](requirements.md) gives the evidence for each requirement.

## Known limits

- **One thread, one process.** A component that hangs or corrupts memory takes everything with it.
- **No watchdog and no safe state.** Shutdown stops the software. It does not make a vehicle safe.
- **Frames of vectors are checked by name only** (D17): not the origin, not the moment, and not for parameters
  or replayed data. Covariances and other matrices have no property type.
- **Simple mock vehicles.** They move, but have no forces, wind, waves, or ground contact. Only the optional
  [JSBSim airplane](jsbsim.md) has realistic motion, and it allocates memory while running.
- **Vehicle files describe sensors and actuators, but nothing links them to components.**
- **Loopback is the only communication channel.** There are no serial or network channels.
- **Log files are written by the main thread**, so a slow disk can delay a real-time run.
- **Linux and Windows on x86-64 only** have been tried, Windows only with GCC from MSYS2.

## If the work continues

In order of value for research use:

1. A VTOL vehicle, the last kind named in the brief that was not tried.
2. Wind and turbulence for the JSBSim airplane.
3. A log writer on its own thread.

Before anything like hardware use, a hazard analysis, process isolation, a watchdog, a qualified toolchain,
and independent review would be needed. That would be a different project.

## Open for the owner

- **D19**, on the teaching controllers, has not been individually reviewed.
- **DEV-13 to DEV-15** were accepted without individual comment. They concern naming, line layout, and file
  headers, and can be revisited in [coding-standard.md](coding-standard.md).
