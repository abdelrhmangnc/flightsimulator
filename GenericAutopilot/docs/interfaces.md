# Public interfaces

## Implemented

The headers are the reference. Each documents its own contract.

| Area | Start with |
|---|---|
| Core types | [`Status.h`](../include/GAF/core/Status.h), [`Result.h`](../include/GAF/core/Result.h), [`Time.h`](../include/GAF/core/Time.h), [`Unit.h`](../include/GAF/core/Unit.h) |
| Math | [`Linear_algebra.h`](../include/GAF/math/Linear_algebra.h), [`Rotation.h`](../include/GAF/math/Rotation.h), [`Geodesy.h`](../include/GAF/math/Geodesy.h) |
| Diagnostics | [`Event_queue.h`](../include/GAF/diagnostics/Event_queue.h) |
| Properties | [`Property_store.h`](../include/GAF/properties/Property_store.h), [`Property_port.h`](../include/GAF/properties/Property_port.h) |
| Component contracts | [`Component_descriptor.h`](../include/GAF/interfaces/Component_descriptor.h) |
| Configuration | [`Configuration_loader.h`](../include/GAF/configuration_xml/Configuration_loader.h), [`Configuration_validator.h`](../include/GAF/configuration/Configuration_validator.h) |
| Components | [`Component.h`](../include/GAF/interfaces/Component.h), [`Component_registry.h`](../include/GAF/components/Component_registry.h) |
| Execution | [`Execution_plan.h`](../include/GAF/scheduler/Execution_plan.h), [`Execution_engine.h`](../include/GAF/scheduler/Execution_engine.h) |
| Running a system | [`System.h`](../include/GAF/runtime/System.h) |
| Controllers and vehicles | [`Controller.h`](../include/GAF/interfaces/Controller.h), [`Vehicle_adapter.h`](../include/GAF/interfaces/Vehicle_adapter.h), [`Hosts.h`](../include/GAF/components/Hosts.h) |
| Hardware abstraction | [`hal`](../include/GAF/hal): time, files, output, sensors, actuator metadata, byte channels, persistent storage |
| Logging | [`Run_log.h`](../include/GAF/logging/Run_log.h), [file formats](logging.md) |
| Mocks and replay | [`Mock_vehicles.h`](../include/GAF/simulation/Mock_vehicles.h), [`Hold_controllers.h`](../include/GAF/simulation/Hold_controllers.h), [`Mock_services.h`](../include/GAF/simulation/Mock_services.h), [`Replay.h`](../include/GAF/simulation/Replay.h) |
| Demo components | [`Demo_components.h`](../include/GAF/demo/Demo_components.h) |
| A complete application | [`Demo_application.cpp`](../examples/Demo_application.cpp) |

Changes from the Phase 1 proposal:

- Parameters stay as text in `System_description`, because their type is known only from the component's
  contract. `resolve_parameters` converts them.
- `validate` takes a `Component_catalog` of contracts rather than the registry, so configuration can be
  checked without any component implementation. The registry will contain a catalog.
- `load_configuration` takes the schema directory.
- `Output_port::invalidate` takes no time: the property keeps the time of its last good value.
- One `write_rejected` event replaces two; its detail gives the reason.
- `System` takes no file system: the application loads the configuration and passes in plain data.
- `System::shut_down` cannot fail, so it returns nothing.
- A new access kind, `framework_write`, covers properties such as `/simulation/time`.
- `File_system` only reads. `Output_directory` writes.
- `Controller` and `Vehicle_adapter` have parameters, so configuration can tune them.
- `Component_catalog` copies the contracts it is given. Host components can therefore build theirs from a
  vehicle's or controller's channel list, and need no hand-written descriptor.
- Vehicles, controllers, and sensors exchange lists of `float64`. A channel of type `vector3` takes three places
  and one of type `attitude` four; `HAL::element_count()` gives the length. `Math::from_value()` and
  `Math::to_value()` convert the plain values to and from the math library's types.
  Name the frame of a vector in its descriptor, or leave it empty if the component accepts any.
- Output files, byte channels, and persistent records use `char`, which avoids pointer casts.
- `Byte_channel::try_send` accepts a whole message or nothing, so messages are never cut.
- `Sensor_provider` has `reset`, so that a replay can start again.
