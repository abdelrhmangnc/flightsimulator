# Configuration reference

The schemas in [`config/schemas`](../config/schemas) are the authority for structure, defaults, and
allowed values, and are commented. This page covers what they cannot express. Complete examples are in
[`examples/configurations`](../examples/configurations).

## Files

The root file (`system`) names the system, sets `base-rate-hz`, and includes the others. Paths are
relative to the root file's directory and may not leave it.

| Category | Files allowed | Content |
|---|---|---|
| `properties` | Several | Property definitions |
| `components` | Several | Component instances and reusable parameter sets |
| `vehicle` | One | Vehicle identity, sensor and actuator metadata |
| `simulation` | One | Clock mode, duration, replay files |
| `logging` | One | Severity, queue size, recorded properties |
| `diagnostics` | One | Queue sizes and thresholds |
| `communication` | One | Named byte channels |

Every file has `schema-version="1.0"`. A DTD is not allowed.

## Rules checked after the schema

- **Properties:** the unit must be SI. Default and bounds must be consistent. Integer bounds must be
  smaller than 2^53 in magnitude. Paths are unique across all files.
- **Components:** ids are unique across all files, and the type must be known to the application.
- **Parameters:** the name must exist on the type, and required ones must be set. Any known unit of the
  right dimension is converted to SI, also for a `vector3`. Integers are never scaled.
- **Parameter sets:** may be used from any components file. A component's own value wins over a set. The
  same parameter from two sets is an error.
- **Ports:** required ports must be connected, each port once. Type must match, and so must unit and,
  for a `vector3`, the coordinate frame if the port has one.
- **Writers:** an `output` property has exactly one writer, and at least one if anything reads it.
  `constant` and `external` properties cannot be written by components.
- **Framework properties:** `/simulation/time`, `/simulation/tick`, `/simulation/status`,
  `/diagnostics/error-count`, and `/components/<id>/status` can be read and recorded, but not defined.
- **Scheduling:** each rate divides the base rate exactly. `phase-ticks` is less than the period in ticks.
  `budget-us` is at most one base tick.
- **Order:** cycles are rejected. Mark one input in the loop `delayed="true"`.

## Component types in the demo program

[component-reference.md](component-reference.md) lists every port and parameter with its unit, default, and
limits. `configuration.txt` in the log directory shows the values used in a run. Another application may
register other types.

| Type | Inputs → outputs | Parameters |
|---|---|---|
| `demo.signal-generator` | → `signal` | `shape` (`sine`, `square`), `amplitude`, `period` |
| `demo.low-pass` | `signal` → `smooth` | `time-constant` |
| `demo.counter` | → `count` | |
| `demo.fault-injector` | `signal` → `signal` | `fault` (`error`, `not-a-number`, `silence`, `degraded`), `start`, `duration` |
| `demo.sender`, `demo.receiver` | `count` →, → `count` | `channel` (id from the communication file) |
| `demo.turntable` | → `attitude`, `angular-rate` | `angular-rate` (about the body axes), `start` (attitude) |
| `demo.body-to-ned` | `attitude`, `body` → `ned` | |
| `mock.rover`, `mock.multirotor` | demands → states | `response-time` |
| `mock.boat` | demands → states | `response-time`, `turning-radius` (smallest possible), `current-north`, `current-east` |
| `mock.helicopter` | demands → states | `response-time`, `spin-up-time` (of the rotor, before it can lift off) |
| `mock.<vehicle>-sensor` | states → states, measured | `noise`, `bias` (fractions of each range), `seed`, `dropout-interval` |
| `mock.<vehicle>-controller` | states → demands | `period`, `amplitude` (fraction of each range) |
| `simulation.height-hold` | `height`, `target` → `climb-rate` | `time-constant`. Teaching controller, for simulation only |
| `simulation.heading-hold` | `heading`, `target` → `turn-rate` | `time-constant`. Teaching controller, for simulation only |
| `replay.<id>` | → one per recorded property | |
| `tutorial.cart`, `tutorial.position-switch` | See the [developer guide](developer-guide.md) | |

Channel names, units, and ranges of the mock vehicles are at the top of each vehicle in
[`Mock_vehicles.cpp`](../src/simulation/Mock_vehicles.cpp). Inputs of vehicles, sensors, and controllers
must all be connected; outputs may be left out. An input outside its range is treated as invalid, and
an output outside its range is a component fault.

The only communication channel type is `loopback`, which returns what was sent.
In a vehicle file, sensors and actuators are descriptive only: they appear in the snapshot, and nothing
connects them to components.

## Properties

| Attribute | Meaning |
|---|---|
| `path` | Lowercase words separated by `/`, for example `/sensors/imu/status` |
| `type` | `bool`, `int32`, `uint32`, `int64`, `float64`, `text` (up to 63 characters), `vector3`, or `attitude` |
| `unit` | An SI unit from the list below. If absent, `1` (no unit) |
| `default` | Value at the start and after a reset |
| `min`, `max` | A write outside them is rejected, and the property becomes invalid. For a `vector3` they apply to each number; an `attitude` has none |
| `frame` | Coordinate frame of a `vector3`, see below. Not allowed for other types |
| `access` | `output` (the default: one component writes it), `constant`, or `external` (the application writes it) |

A reader gets the value with a quality: `never-written`, `valid`, `stale` (older than the reader's
`max-age-ms`), or `invalid`. An invalid property keeps its last good value. A value whose time lies in the
future is invalid, because its source has a wrong clock.

A `vector3` is written as three numbers with spaces between them, for example `default="2 0 0.5"`. All three
have the same unit. `frame` names its coordinate frame, for example `body` (forward, right, down), `ned`
(north, east, down), or a name of your own. A port that expects a certain frame can only be connected to a
property that states it. [component-reference.md](component-reference.md) lists the frame after the type.

An `attitude` is a unit quaternion `w x y z` that converts body coordinates (forward, right, down) to
north-east-down. `1 0 0 0` is level and facing north. From yaw, pitch, and roll:

    w = cos(r/2)cos(p/2)cos(y/2) + sin(r/2)sin(p/2)sin(y/2)
    x = sin(r/2)cos(p/2)cos(y/2) - cos(r/2)sin(p/2)sin(y/2)
    y = cos(r/2)sin(p/2)cos(y/2) + sin(r/2)cos(p/2)sin(y/2)
    z = cos(r/2)cos(p/2)sin(y/2) - sin(r/2)sin(p/2)cos(y/2)

Write enough digits: the length must be 1 to about 1e-6, or the value is rejected.
`examples/configurations/attitude.xml` uses both types.

Properties that the framework provides:

| Path | Type | Content |
|---|---|---|
| `/simulation/time` | float64, s | Time since the start |
| `/simulation/tick` | int64 | Number of the current tick |
| `/simulation/status` | uint32 | `System_state`, numbered as in [logging.md](logging.md) |
| `/diagnostics/error-count` | int64 | Events of severity error or fatal so far |
| `/components/<id>/status` | uint32 | 0 created, 1 configured, 2 initialized, 3 enabled, 4 faulted, 5 shut down |

## Units

`1 % m km ft m^2 kg kg/m^3 kg.m^2 s ms us Hz A V W T uT K degC rad deg rad/s deg/s rpm rad/s^2 m/s km/h
kt m/s^2 N N.m Pa hPa`. To add one, add a row in `src/core/Unit.cpp`.
