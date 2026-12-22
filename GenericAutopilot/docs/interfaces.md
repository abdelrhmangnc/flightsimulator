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
| Hardware abstraction | [`File_system.h`](../include/GAF/hal/File_system.h), [`Time_service.h`](../include/GAF/hal/Time_service.h), [`Diagnostic_sink.h`](../include/GAF/hal/Diagnostic_sink.h) |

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
- `File_system` only reads for now. Writing arrives with logging.

# Proposed for Phase 4

These blocks compile, in order, after the implemented headers.

```cpp
#include <GAF/properties/Property_store.h>
#include <GAF/core/Span.h>
```

## 1. Hardware abstraction

```cpp
namespace GAF::HAL {

struct Channel_descriptor {
    std::string_view name{};
    Unit unit{};
    float64 minimum{0.0};
    float64 maximum{0.0};
};

class Sensor_provider {
public:
    virtual ~Sensor_provider() = default;
    virtual Span<const Channel_descriptor> channels() const noexcept = 0;
    // Fills one sample per channel. Sample time is acquisition time, not call time.
    virtual Status poll(Time_point now, Span<Sample<float64>> samples) noexcept = 0;
};

// Metadata only: there is deliberately no command method.
class Actuator_metadata_provider {
public:
    virtual ~Actuator_metadata_provider() = default;
    virtual Span<const Channel_descriptor> actuators() const noexcept = 0;
};

// Non-blocking. A full or empty channel returns zero bytes, not an error.
class Byte_channel {
public:
    virtual ~Byte_channel() = default;
    virtual Result<std::size_t> try_send(Span<const std::uint8_t> bytes) noexcept = 0;
    virtual Result<std::size_t> try_receive(Span<std::uint8_t> buffer) noexcept = 0;
};

class Output_file {
public:
    virtual ~Output_file() = default;
    virtual Status write(Span<const std::uint8_t> bytes) noexcept = 0;
    virtual Status flush() noexcept = 0;
};

class Persistent_store {
public:
    virtual ~Persistent_store() = default;
    virtual Result<std::size_t> load(std::string_view key, Span<std::uint8_t> buffer) noexcept = 0;
    virtual Status store(std::string_view key, Span<const std::uint8_t> bytes) noexcept = 0;
};

} // namespace GAF::HAL
```

## 2. Controllers and vehicles

Both see only named numeric channels. Generic host components connect the channels to
properties, so implementations need no knowledge of the property system or scheduler.

```cpp
namespace GAF {

class Controller {
public:
    virtual ~Controller() = default;
    virtual Span<const HAL::Channel_descriptor> inputs() const noexcept = 0;
    // Abstract demands, not actuator commands.
    virtual Span<const HAL::Channel_descriptor> demands() const noexcept = 0;
    virtual Status reset() noexcept = 0;
    virtual Status update(Duration step, Span<const Sample<float64>> inputs,
                          Span<float64> demands) noexcept = 0;
};

// Implemented by mock vehicles now and by external simulator bridges later.
class Vehicle_adapter {
public:
    virtual ~Vehicle_adapter() = default;
    virtual std::string_view vehicle_type() const noexcept = 0;
    virtual Span<const HAL::Channel_descriptor> demands() const noexcept = 0;
    virtual Span<const HAL::Channel_descriptor> states() const noexcept = 0;
    virtual Status reset() noexcept = 0;
    virtual Status step(Time_point now, Duration step, Span<const Sample<float64>> demands,
                        Span<float64> states) noexcept = 0;
};

} // namespace GAF
```
