# Configuration reference

The schemas in [`config/schemas`](../config/schemas) are the authority for structure, defaults, and
allowed values, and are commented. This page covers what they cannot express. A complete example is
`valid_files()` in [`tests/unit/Loader_tests.cpp`](../tests/unit/Loader_tests.cpp).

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
  right dimension is converted to SI. Integers are never scaled.
- **Parameter sets:** may be used from any components file. A component's own value wins over a set. The
  same parameter from two sets is an error.
- **Ports:** required ports must be connected, each port once. Type must match, and so must unit.
- **Writers:** an `output` property has exactly one writer, and at least one if anything reads it.
  `constant` and `external` properties cannot be written by components.
- **Framework properties:** `/simulation/time`, `/simulation/tick`, `/simulation/status`,
  `/diagnostics/error-count`, and `/components/<id>/status` can be read and recorded, but not defined.
- **Scheduling:** each rate divides the base rate exactly. `phase-ticks` is less than the period in ticks.
  `budget-us` is at most one base tick.
- **Order:** cycles are rejected. Mark one input in the loop `delayed="true"`.

## Units

`1 % m km ft m^2 kg kg/m^3 kg.m^2 s ms us Hz A V W T uT K degC rad deg rad/s deg/s rpm rad/s^2 m/s km/h
kt m/s^2 N N.m Pa hPa`. To add one, add a row in `src/core/Unit.cpp`.
