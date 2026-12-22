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
| Files | [`File_system.h`](../include/GAF/hal/File_system.h) |

Changes from the Phase 1 proposal:

- Parameters stay as text in `System_description`, because their type is known only from the component's
  contract. `resolve_parameters` converts them.
- `validate` takes a `Component_catalog` of contracts rather than the registry, so configuration can be
  checked without any component implementation. The registry will contain a catalog.
- `load_configuration` takes the schema directory.
- `Output_port::invalidate` takes no time: the property keeps the time of its last good value.
- One `write_rejected` event replaces two; its detail gives the reason.
- `File_system` only reads for now. Writing arrives with logging.

# Proposed for Phases 3 and 4

These blocks compile, in order, after the implemented headers.

```cpp
#include <GAF/configuration/Configuration_validator.h>
#include <GAF/hal/File_system.h>
#include <GAF/properties/Property_store.h>

#include <functional>
#include <memory>
```

## 1. Components

```cpp
namespace GAF {

// Connects a component's member ports to the properties named in configuration.
// Binding an undeclared port, or leaving a declared required port unbound, is an error.
class Port_binder {
public:
    template <typename T> Status bind(std::string_view port_name, Input_port<T>& port);
    template <typename T> Status bind(std::string_view port_name, Output_port<T>& port);
};

struct Execution_context {
    std::int64_t tick{0};
    Time_point now{};
    Duration step{};    // nominal period of this component
};

enum class Health : std::uint8_t { healthy, degraded, failed };
struct Component_report { Health health{Health::healthy}; std::int32_t detail_code{0}; };

// The component manager owns the lifecycle state and never calls these out of order,
// so an implementation does not need to check its own state.
class Component {
public:
    virtual ~Component() = default;
    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    virtual Status configure(const Parameter_set& parameters, Port_binder& ports) = 0; // init only
    virtual Status initialize() = 0;                                                   // init only
    virtual Status reset() noexcept = 0;
    virtual Status enable() noexcept = 0;
    virtual Status execute(const Execution_context& context) noexcept = 0;
    virtual Status disable() noexcept = 0;
    virtual void shutdown() noexcept = 0;
    virtual Component_report report() const noexcept = 0;
protected:
    Component() = default;
};

// Factories may capture HAL services by reference at the composition root, which is
// how a component gets a dependency without a global or a service locator.
using Component_factory = std::function<std::unique_ptr<Component>()>;

class Component_registry {   // init only
public:
    Status add(const Component_descriptor& descriptor, Component_factory factory);
    const Component_catalog& catalog() const noexcept;
    std::unique_ptr<Component> create(std::string_view type_name) const;
};

enum class Component_state : std::uint8_t {
    created, configured, initialized, enabled, faulted, shut_down
};

} // namespace GAF
```

## 2. Hardware abstraction

```cpp
namespace GAF::HAL {

// Drives the main loop. The simulated version jumps to the requested time;
// the desktop version sleeps until it.
class Time_service {
public:
    virtual ~Time_service() = default;
    virtual Time_point now() const noexcept = 0;
    virtual Status wait_until(Time_point time) noexcept = 0;
};

// Measures execution cost only. Never visible to components.
class Stopwatch {
public:
    virtual ~Stopwatch() = default;
    virtual Duration elapsed() const noexcept = 0;
};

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

// Receives events outside component execution, when the event queue is drained.
class Diagnostic_sink {
public:
    virtual ~Diagnostic_sink() = default;
    virtual Status consume(const Event& event) noexcept = 0;
};

} // namespace GAF::HAL
```

## 3. Controllers and vehicles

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

## 4. Execution and the application facade

```cpp
namespace GAF {

struct Plan_entry {
    std::size_t component_index{0U};
    std::int32_t divider{1};
    std::int32_t phase{0};
    Duration budget{};
};

// Immutable. An alternative execution backend is another consumer of this plan.
struct Execution_plan {
    std::int32_t base_rate_hz{0};
    std::vector<Plan_entry> entries{};                               // execution order
    std::vector<std::pair<std::size_t, std::size_t>> precedence{};     // for later backends
};
Result<Execution_plan> build_plan(const System_description& system, Configuration_report& report);

enum class System_state : std::uint8_t {
    created, configured, initialized, running, paused, faulted, shut_down
};

struct Services {
    HAL::Time_service& time;
    HAL::Stopwatch& stopwatch;
    HAL::File_system& files;
};

class System {
public:
    System(Services services, const Component_registry& registry);
    Status configure(const System_description& description, Configuration_report& report);
    Status initialize();
    Status start() noexcept;
    Status step() noexcept;                     // one base tick
    Status run(std::int64_t ticks) noexcept;
    Status pause() noexcept;
    Status reset() noexcept;                    // paused -> initialized
    Status shut_down() noexcept;                // idempotent
    System_state state() const noexcept;
};

} // namespace GAF
```
