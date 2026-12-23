// A named channel of a sensor, actuator, controller, or vehicle.
#ifndef GAF_HAL_CHANNEL_H
#define GAF_HAL_CHANNEL_H

#include <GAF/core/Span.h>
#include <GAF/core/Unit.h>
#include <GAF/properties/Property_port.h>

#include <string_view>

namespace GAF::HAL
{

struct Channel_descriptor
{
    std::string_view name{}; // must outlive every user of the descriptor
    Unit unit{};             // SI
    float64 minimum{0.0};    // for a vector, of each element; not used for an attitude
    float64 maximum{0.0};
    Property_type type{Property_type::real64}; // or vector3, or attitude
    std::string_view frame{};                  // of a vector3, as in Port_descriptor
};

// Channel values are passed as one list of numbers: a vector takes three places (x y z) and an attitude four
// (w x y z). This is the length of the list.
inline std::size_t element_count(const Span<const Channel_descriptor> channels) noexcept
{
    std::size_t count{0U};
    for (const Channel_descriptor& channel : channels)
    {
        count += GAF::element_count(channel.type);
    }
    return count;
}

} // namespace GAF::HAL

#endif
