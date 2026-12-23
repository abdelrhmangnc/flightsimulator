# Airplanes simulated by JSBSim

[JSBSim](https://github.com/JSBSim-Team/jsbsim) is an established open-source flight dynamics library. The
optional component type `jsbsim.airplane` lets a JSBSim aircraft take the place of a mock vehicle. Reasons
for the choice are in [decision D15](decisions.md).

It is for simulation only. JSBSim's aircraft files are educational models, not validated data for a real
airplane. The framework contributes no control law: in the examples the controls move in fixed patterns.

## Build and run

    cmake --preset jsbsim
    cmake --build --preset jsbsim
    ctest --preset jsbsim
    ./build/jsbsim/examples/gaf_run examples/configurations/jsbsim-airplane.xml

The first command downloads JSBSim 1.3.3 (about 100 more files to compile) and checks it against a pinned
SHA-256. To build without a network, set `FETCHCONTENT_SOURCE_DIR_JSBSIM` to an unpacked copy, which is
then not checked. Other presets do not contain the airplane, and refuse these configurations.

`jsbsim-glider.xml` differs only in the aircraft name and the starting speed.

## Ports and parameters

| | Name | Type | Unit | Default | Minimum | Maximum |
|---|---|---|---|---|---|---|
| Input | `aileron` | float64 | 1 | required | | |
| Input | `elevator` | float64 | 1 | required | | |
| Input | `rudder` | float64 | 1 | required | | |
| Input | `throttle` | float64 | 1 | required | | |
| Output | `north` | float64 | m | optional | | |
| Output | `east` | float64 | m | optional | | |
| Output | `height` | float64 | m | optional | | |
| Output | `latitude` | float64 | rad | optional | | |
| Output | `longitude` | float64 | rad | optional | | |
| Output | `roll` | float64 | rad | optional | | |
| Output | `pitch` | float64 | rad | optional | | |
| Output | `heading` | float64 | rad | optional | | |
| Output | `roll-rate` | float64 | rad/s | optional | | |
| Output | `pitch-rate` | float64 | rad/s | optional | | |
| Output | `yaw-rate` | float64 | rad/s | optional | | |
| Output | `airspeed` | float64 | m/s | optional | | |
| Output | `climb-rate` | float64 | m/s | optional | | |
| Output | `position` | vector3, ned | m | optional | | |
| Output | `velocity` | vector3, ned | m/s | optional | | |
| Output | `attitude` | attitude | 1 | optional | | |
| Output | `angular-rate` | vector3, body | rad/s | optional | | |
| Parameter | `aircraft` | text | 1 | required |  |  |
| Parameter | `physics-rate` | int32 | 1 | 100 | 50 | 10000 |
| Parameter | `height` | float64 | m | 1000 | 0 | 20000 |
| Parameter | `airspeed` | float64 | m/s | 50 | 0 | 500 |
| Parameter | `heading` | float64 | rad | 0 | -3.141592653589793 | 6.283185307179586 |
| Parameter | `latitude` | float64 | rad | 0 | -1.5 | 1.5 |
| Parameter | `longitude` | float64 | rad | 0 | -3.141592653589793 | 3.141592653589793 |

- `aircraft` names a directory in JSBSim's `aircraft` directory, such as `c172p`, `J3Cub`, or `sgs126`. A path
  is refused. Tests cover these three aircraft. Others may ignore a control or need extra settings.
- `physics-rate` is how often JSBSim computes the motion. The component's rate must divide it exactly.
  Otherwise the first step fails, which is a component fault.
- Demands are positions of the controls, as fractions of full travel. A positive aileron rolls right, a
  positive elevator lowers the nose, and a positive rudder turns the nose left. A demand that is missing or
  invalid counts as zero: neutral controls and idling engines.
- `north` and `east` are measured from the start, in the horizontal plane there. Because the Earth is
  curved, `height` is not measured from that plane but from the WGS84 ellipsoid.
- `position`, `velocity`, `attitude`, and `angular-rate` repeat the single numbers as vectors. `position` is
  north-east-down from the start, like `north` and `east`, so its third element is not minus `height`.
  `velocity` is relative to the ground, in north-east-down directions at the airplane. `angular-rate` is about
  the airplane's forward, right, and down axes.
- All engines run from the start, and their propellers begin near full speed whatever the throttle. The
  first seconds therefore contain a transient.
- There is no wind, and the ground is a smooth ellipsoid.

## What is checked

| Property | Test |
|---|---|
| Same motion as JSBSim used directly, to a relative 1e-9 over 10 s | `Jsbsim.MatchesJsbsimUsedDirectly` |
| Vectors and attitude agree with the single numbers | `Jsbsim.VectorsAgreeWithSingleNumbers` |
| Start state and directions of the controls | `Jsbsim.StartsAsConfigured`, `Jsbsim.ControlsActInTheDocumentedDirections` |
| Exact repetition after a reset and between runs | `Jsbsim.RepeatsExactlyAfterReset`, `Jsbsim.ExamplesRepeatExactly` |
| Unknown or damaged aircraft are reported at startup | `Jsbsim.ProblemsWithTheAircraftAreFoundAtStartup` |
| Nothing escapes when the airplane hits the ground | `Jsbsim.HittingTheGroundIsContained` |

This shows that the adapter passes data faithfully. It says nothing about how well JSBSim's models match
real aircraft.

## Limits

- **Memory is allocated in every step**, about 2 to 5 times in the aircraft measured. The framework itself still
  allocates nothing while running, but a system with this component has no bounded step time. Do not use it
  to judge real-time behavior.
- **A reset reads the aircraft files again**, because JSBSim's own reset leaves some aircraft in a slightly
  different state. A changed file therefore changes the next run.
- **A crash inside JSBSim ends the program.** Exceptions are contained; memory errors cannot be.
- **Aircraft files are trusted input.** They can make JSBSim open files and network ports.
- **The environment can influence JSBSim.** `JSBSIM_DISPERSE`, which randomizes aircraft, is refused.

## License

JSBSim is licensed under LGPL-2.1, not MIT, and is linked statically. Nothing from it is stored in this
repository. If you give someone a program built with it, the LGPL's conditions apply, such as making it
possible to relink with a changed JSBSim. The aircraft files carry their own terms.
