// Owns every property. Must outlive the ports it hands out, and is not movable for that reason.
#ifndef GAF_PROPERTIES_PROPERTY_STORE_H
#define GAF_PROPERTIES_PROPERTY_STORE_H

#include <GAF/properties/Property_port.h>

#include <functional>
#include <map>
#include <tuple>
#include <vector>

namespace GAF
{

struct Input_options
{
    Unit unit{};
    Duration max_age{};  // zero disables the staleness check
    bool delayed{false}; // read the value from the start of the tick
};

class Property_store
{
public:
    // The recorder must outlive the store.
    Property_store(Event_recorder& events, std::size_t external_write_capacity);
    ~Property_store() = default;
    Property_store(const Property_store&) = delete;
    Property_store& operator=(const Property_store&) = delete;

    // ---- Startup only: these may allocate. ----

    // Adds a property. Refused after seal().
    Status define(const Property_definition& definition);
    // Fixes the set of properties. Ports can be resolved only afterwards.
    Status seal() noexcept;
    template <typename T>
    Result<Input_port<T>> resolve_input(std::string_view path, const Input_options& options);
    // Each property accepts one claim, ever. Only framework_id may claim framework_write properties,
    // and it may claim nothing else.
    template <typename T>
    Result<Output_port<T>> claim_output(std::string_view path, const Unit& unit, Component_id owner);

    // ---- Run time: these never allocate. ----

    // Applies external writes in request order, then latches the values delayed inputs will read.
    void begin_tick(Time_point now) noexcept;
    // Marks every property written by this component invalid, for example after a fault.
    void invalidate_outputs(Component_id owner) noexcept;
    // Returns every property to its default value and discards queued external writes.
    void reset_values() noexcept;
    // Queues a write to an external_write property. A rejected request leaves the property as it was.
    Status request_external_write(Property_id id, const Property_value& value, Time_point now) noexcept;

    // ---- Introspection. ----

    Result<Property_id> find(std::string_view path) const noexcept;
    std::size_t size() const noexcept;
    // Null if the id is unknown.
    const Property_definition* definition(Property_id id) const noexcept;
    // The component that writes the property, or framework_id.
    Component_id owner(Property_id id) const noexcept;
    // What an input port with these options would report. Invalid if the id is unknown.
    Quality input_quality(Property_id id, Duration max_age, bool delayed, Time_point now) const noexcept;
    // Current value for logging. Never reports stale, which only a reader can judge.
    Result<Sample<Property_value>> sample(Property_id id) const noexcept;

private:
    struct Entry
    {
        Property_definition definition{};
        std::size_t slot{0U}; // index into the slot vector for the property's type
    };
    struct External_write
    {
        Property_id id{};
        Property_value value{};
    };
    template <typename T>
    using Slots = std::vector<Property_slot<T>>;

    template <typename T>
    void add_slot(const Property_definition& definition, Property_id id);
    template <typename T>
    Result<Property_slot<T>*> find_slot(std::string_view path, const Unit& unit);
    const Entry* entry(Property_id id) const noexcept;

    Event_recorder& events_;
    bool sealed_{false};
    std::map<std::string, Property_id, std::less<>> ids_{};
    std::vector<Entry> entries_{};
    std::tuple<Slots<bool>,
               Slots<std::int32_t>,
               Slots<std::uint32_t>,
               Slots<std::int64_t>,
               Slots<float64>,
               Slots<Text>,
               Slots<Vector3_value>,
               Slots<Attitude_value>>
        slots_{};
    std::vector<External_write> external_writes_;
    std::size_t external_write_count_{0U};
};

} // namespace GAF

#endif
