// Resolved access to one property. Using a port is a pointer dereference, never a string lookup.
#ifndef GAF_PROPERTIES_PROPERTY_PORT_H
#define GAF_PROPERTIES_PROPERTY_PORT_H

#include <GAF/core/Identifier.h>
#include <GAF/core/Time.h>
#include <GAF/properties/Property_definition.h>

namespace GAF
{

class Event_recorder;

enum class Quality : std::uint8_t
{
    never_written, // still holds the default value
    valid,
    stale,  // older than the reader's max-age
    invalid // the last write was rejected, or the producer invalidated it
};

// Name used in logs, such as "never-written".
std::string_view to_text(Quality quality) noexcept;

template <typename T>
struct Sample
{
    T value{};
    Time_point time{}; // when the value was acquired or computed
    Quality quality{Quality::never_written};
};

// Storage of one property. Belongs to Property_store; other code uses ports.
template <typename T>
struct Property_slot
{
    Sample<T> current{};
    Sample<T> latched{}; // copy taken at the start of the tick, for delayed inputs
    std::optional<float64> minimum{};
    std::optional<float64> maximum{};
    Property_id id{};
    Component_id owner{framework_id};
    Access access{Access::owner_write};
    bool is_claimed{false};
    bool is_latched{false};
    Event_recorder* events{nullptr};
};

// Quality as seen by a reader that accepts values up to max_age old. Zero disables the check.
// A value from the future is invalid: its source has a wrong clock, so its age cannot be judged.
Quality quality_for_reader(Quality quality, Time_point time, Access access, Duration max_age, Time_point now) noexcept;

template <typename T>
class Input_port
{
public:
    using Value = T;
    // An unconnected port reads as invalid.
    Sample<T> read(Time_point now) const noexcept;
    bool is_connected() const noexcept
    {
        return slot_ != nullptr;
    }

private:
    friend class Property_store;
    const Property_slot<T>* slot_{nullptr};
    Duration max_age_{};
    bool delayed_{false};
};

template <typename T>
class Output_port
{
public:
    using Value = T;
    // A non-finite or out-of-range value is rejected: the last good value and its time are kept,
    // the property becomes invalid, and an event is recorded.
    Status write(const T& value, Time_point time) noexcept;
    // Marks the property invalid without changing its value.
    void invalidate() noexcept;
    bool is_connected() const noexcept
    {
        return slot_ != nullptr;
    }

private:
    friend class Property_store;
    Property_slot<T>* slot_{nullptr};
};

} // namespace GAF

#endif
