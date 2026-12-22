# Public interfaces (proposal)

Status: **proposed, awaiting approval**. These are declarations, not an implementation.
The C++ blocks form one translation unit when concatenated in order, and that unit was
syntax-checked with GCC 13 and Clang 18 (see [Verification](architecture.md#12-what-was-checked-in-phase-1)).
Phase 2 onward splits them into one header per type.

Rules that apply throughout:

- Names follow JSF++ (AV Rules 45 to 52), as the existing `Eureka` code largely does.
- Counts, rates, and ticks are signed, because JSF++ prohibits unsigned arithmetic (AV Rule 163).
- The layout here is compact for reading. Source files use the JSF++ layout (AV Rules 58 to 63).
- "Init only" functions may allocate. Everything else must not allocate, block, or throw.
- Every fallible function returns a `[[nodiscard]]` `Status` or `Result`.
- Stored physical values are SI (angles in radians).

## 1. Core types

```cpp
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace GAF {

using float64 = double;
static_assert(sizeof(float64) == 8U, "float64 must be 64 bits wide");

enum class Status_code : std::uint8_t {
    ok, invalid_argument, not_found, already_exists, type_mismatch, unit_mismatch,
    out_of_range, not_finite, permission_denied, invalid_state, capacity_exceeded,
    invalid_configuration, unavailable_data, end_of_data, io_error, component_fault
};

class [[nodiscard]] Status {
public:
    constexpr Status() noexcept = default;
    constexpr explicit Status(Status_code code) noexcept : code_{code} {}
    constexpr bool is_ok() const noexcept { return code_ == Status_code::ok; }
    constexpr Status_code code() const noexcept { return code_; }
private:
    Status_code code_{Status_code::ok};
};

// Value or error. value() requires is_ok(); this is asserted in checked builds.
template <typename T>
class [[nodiscard]] Result {
public:
    explicit Result(T value) : value_{std::move(value)} {}
    explicit Result(Status error) : status_{error} {}
    bool is_ok() const noexcept { return value_.has_value(); }
    Status status() const noexcept { return status_; }
    T& value() noexcept { return *value_; }
    const T& value() const noexcept { return *value_; }
private:
    std::optional<T> value_{};
    Status status_{};
};

// Non-owning view (C++17 has no std::span).
template <typename T>
class Span {
public:
    constexpr Span() noexcept = default;
    constexpr Span(T* data, std::size_t size) noexcept : data_{data}, size_{size} {}
    constexpr T* begin() const noexcept { return data_; }
    constexpr T* end() const noexcept { return data_ + size_; }
    constexpr std::size_t size() const noexcept { return size_; }
    constexpr T& operator[](std::size_t i) const noexcept { return data_[i]; }
private:
    T* data_{nullptr};
    std::size_t size_{0U};
};

class Duration {
public:
    constexpr Duration() noexcept = default;
    static constexpr Duration from_ns(std::int64_t ns) noexcept { return Duration{ns}; }
    constexpr std::int64_t ns() const noexcept { return ns_; }
private:
    constexpr explicit Duration(std::int64_t ns) noexcept : ns_{ns} {}
    std::int64_t ns_{0};
};

// Framework time since the start of the run. Never wall-clock date/time.
class Time_point {
public:
    constexpr Time_point() noexcept = default;
    static constexpr Time_point from_ns(std::int64_t ns) noexcept { return Time_point{ns}; }
    constexpr std::int64_t ns() const noexcept { return ns_; }
private:
    constexpr explicit Time_point(std::int64_t ns) noexcept : ns_{ns} {}
    std::int64_t ns_{0};
};

// Distinct id types so that a component id cannot be passed as a property id.
template <typename Tag>
struct Id { std::uint32_t value{0U}; };
using Component_id = Id<struct Component_tag>;
using Property_id = Id<struct Property_tag>;

// Dimension exponents: m, kg, s, A, K, mol, cd, rad. Angle is tracked so that
// "rad" and "1" are different. scale/offset convert configuration text to SI.
struct Unit {
    std::string_view symbol{"1"};
    std::array<std::int8_t, 8> exponents{};
    float64 scale{1.0};
    float64 offset{0.0};
};
Result<Unit> find_unit(std::string_view symbol) noexcept;

} // namespace GAF
```

## 2. Diagnostics

```cpp
namespace GAF {

enum class Severity : std::uint8_t { debug, info, warning, error, fatal };

enum class Event_code : std::uint16_t {
    state_changed, transition_rejected, component_fault, component_isolated, deadline_overrun, tick_slip,
    input_became_stale, input_became_invalid, input_recovered,
    write_rejected_not_finite, write_rejected_out_of_range,
    log_records_dropped, shutdown_requested
};

// Fixed size and trivially copyable, so recording never allocates.
struct Event {
    std::int64_t sequence{0};
    Time_point time{};
    Event_code code{};
    Severity severity{Severity::info};
    Component_id source{};
    Property_id property{};
    std::int64_t detail{0};
    float64 value{0.0};
};

class Event_recorder {
public:
    virtual ~Event_recorder() = default;
    // Always increments the per-code counter. If the bounded queue is full the
    // record is dropped and the drop is itself counted and reported.
    virtual void record(const Event& event) noexcept = 0;
    virtual std::int64_t count(Event_code code) const noexcept = 0;
    virtual std::int64_t dropped() const noexcept = 0;
protected:
    Event_recorder() = default;
    Event_recorder(const Event_recorder&) = default;
    Event_recorder& operator=(const Event_recorder&) = default;
};

} // namespace GAF
```

## 3. Property system

```cpp
namespace GAF {

using Text = std::array<char, 64>;  // NUL-terminated, fixed capacity

enum class Property_type : std::uint8_t { boolean, int32, uint32, int64, real64, text };
using Property_value = std::variant<bool, std::int32_t, std::uint32_t, std::int64_t, float64, Text>;

enum class Access : std::uint8_t {
    constant,        // set by configuration only
    owner_write,     // written by its single owner
    external_write   // owned by the framework; external requests applied at tick start
};

enum class Quality : std::uint8_t { never_written, valid, stale, invalid };

template <typename T>
struct Sample {
    T value{};
    Time_point time{};
    Quality quality{Quality::never_written};
};

struct Property_definition {          // init only
    std::string path{};               // "/sensors/imu/status"
    Property_type type{Property_type::real64};
    Unit unit{};
    Property_value default_value{};
    std::optional<float64> minimum{};
    std::optional<float64> maximum{};
    Access access{Access::owner_write};
    std::string description{};
};

template <typename T> struct Property_slot;  // private to the property library

// Resolved read handle: a pointer dereference, no string lookup.
template <typename T>
class Input_port {
public:
    // Stale is evaluated here against the max-age declared for this input.
    Sample<T> read(Time_point now) const noexcept;
private:
    friend class Property_store;
    const Property_slot<T>* slot_{nullptr};
    Duration max_age_{};
    bool delayed_{false};   // reads the value latched at tick start
};

// Resolved write handle. Exactly one exists per property.
template <typename T>
class Output_port {
public:
    // Non-finite or out-of-range input: keeps the last good value, marks the
    // property invalid, records an event, and returns the error.
    Status write(T value, Time_point time) noexcept;
    void invalidate(Time_point time) noexcept;
private:
    friend class Property_store;
    Property_slot<T>* slot_{nullptr};
};

struct Input_options {
    Unit unit{};
    Duration max_age{};     // zero disables the staleness check
    bool delayed{false};
};

class Property_store {
public:
    explicit Property_store(Event_recorder& events);

    // Init only. define() is refused after seal(); ports resolve only after seal(),
    // so slot addresses are stable for the life of the store.
    Status define(const Property_definition& definition);
    Status seal();
    template <typename T>
    Result<Input_port<T>> resolve_input(std::string_view path, const Input_options& options) const;
    template <typename T>
    Result<Output_port<T>> claim_output(std::string_view path, const Unit& unit, Component_id owner);

    // Run time. Copies delayed properties and applies queued external writes.
    void begin_tick(Time_point now) noexcept;
    Status request_external_write(Property_id id, const Property_value& value) noexcept;
};

} // namespace GAF
```

## 4. Components

A `Component_descriptor` is the static contract of a component type. Configuration is checked
against it before any component is constructed.

```cpp
namespace GAF {

struct Parameter_descriptor {
    std::string_view name{};
    Property_type type{Property_type::real64};
    Unit unit{};
    std::optional<Property_value> default_value{};  // absent means required
    std::optional<float64> minimum{};
    std::optional<float64> maximum{};
};

struct Port_descriptor {
    std::string_view name{};
    Property_type type{Property_type::real64};
    Unit unit{};
    bool required{true};
};

struct Component_descriptor {
    std::string_view type_name{};      // value of the XML "type" attribute
    std::uint32_t contract_version{1U};
    Span<const Parameter_descriptor> parameters{};
    Span<const Port_descriptor> inputs{};
    Span<const Port_descriptor> outputs{};
};

// Values already validated, defaulted, and converted to SI.
class Parameter_set {
public:
    template <typename T> Result<T> get(std::string_view name) const;
};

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
    const Component_descriptor* find(std::string_view type_name) const noexcept;
    std::unique_ptr<Component> create(std::string_view type_name) const;
};

enum class Component_state : std::uint8_t {
    created, configured, initialized, enabled, faulted, shut_down
};
enum class Fault_policy : std::uint8_t { shut_down_system, isolate_component };

} // namespace GAF
```

## 5. Hardware abstraction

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

class File_system {   // init only, apart from writes through an open Output_file
public:
    virtual ~File_system() = default;
    virtual Result<std::string> read_all(std::string_view path) = 0;
    virtual Result<std::unique_ptr<Output_file>> create(std::string_view path) = 0;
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

## 6. Controllers and vehicles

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

## 7. Configuration, execution, and the application facade

```cpp
namespace GAF {

struct Source_location { std::string file{}; std::int32_t line{0}; };
struct Configuration_issue {
    Severity severity{Severity::error};
    Status_code code{Status_code::invalid_configuration};
    Source_location where{};
    std::string message{};
};
// Collects every issue found, rather than stopping at the first.
using Configuration_report = std::vector<Configuration_issue>;

struct Connection {
    std::string port{};
    std::string property{};
    Duration max_age{};
    bool delayed{false};
    Source_location where{};
};

struct Component_description {
    std::string id{};
    std::string type{};
    std::int32_t rate_hz{1};
    std::int32_t phase_ticks{0};
    Duration budget{};
    Fault_policy on_fault{Fault_policy::shut_down_system};
    std::vector<std::pair<std::string, Property_value>> parameters{};
    std::vector<Connection> inputs{};
    std::vector<Connection> outputs{};
    std::vector<std::string> after{};
    Source_location where{};
};

// Plain data. No XML type appears in this or any other public header.
struct System_description {
    std::int32_t base_rate_hz{0};
    std::vector<Property_definition> properties{};
    std::vector<Component_description> components{};
    // vehicle, simulation, logging, diagnostics and communication sections follow
};

// Stage 1: well-formedness and XSD. Stage 2: semantic checks against descriptors.
Result<System_description> load_configuration(HAL::File_system& files, std::string_view root_file,
                                              Configuration_report& report);
Status validate(const System_description& system, const Component_registry& registry,
                Configuration_report& report);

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

// Exact for any tick count: no accumulated rounding, no overflow in the product.
constexpr Time_point tick_time(std::int64_t tick, std::int64_t base_rate_hz) noexcept {
    constexpr std::int64_t ns_per_s{1'000'000'000};
    return Time_point::from_ns(((tick / base_rate_hz) * ns_per_s)
                               + (((tick % base_rate_hz) * ns_per_s) / base_rate_hz));
}
static_assert(tick_time(600LL * 86'400LL, 600LL).ns() == 86'400'000'000'000LL);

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
