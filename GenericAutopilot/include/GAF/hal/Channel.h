// A named numeric channel of a sensor, actuator, controller, or vehicle.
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
    float64 minimum{0.0};
    float64 maximum{0.0};
};

} // namespace GAF::HAL

#endif
