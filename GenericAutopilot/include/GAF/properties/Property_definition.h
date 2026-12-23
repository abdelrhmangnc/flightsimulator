// Everything about a property that is fixed at startup.
#ifndef GAF_PROPERTIES_PROPERTY_DEFINITION_H
#define GAF_PROPERTIES_PROPERTY_DEFINITION_H

#include <GAF/core/Unit.h>
#include <GAF/properties/Property_value.h>

#include <optional>
#include <string>

namespace GAF
{

enum class Access : std::uint8_t
{
    constant,       // keeps its default value
    owner_write,    // written by exactly one component
    external_write, // set from outside through a request, applied at the start of a tick
    framework_write // written by the framework itself, for example the current time
};

struct Property_definition
{
    std::string path{}; // for example "/sensors/imu/status"
    Property_type type{Property_type::real64};
    Unit unit{};
    Property_value default_value{0.0};
    std::optional<float64> minimum{};
    std::optional<float64> maximum{};
    Access access{Access::owner_write};
    std::string description{};
    std::string frame{}; // coordinate frame of a vector3, for example "ned"; empty if not stated
};

// Absolute path of lowercase segments: each starts with a letter and continues with letters,
// digits, or '-'.
bool is_valid_path(std::string_view path) noexcept;

// Checks one value against finiteness and bounds. Bounds apply to each element of a vector. An attitude must
// be a unit quaternion, and has no bounds.
Status check_value(const Property_value& value,
                   const std::optional<float64>& minimum,
                   const std::optional<float64>& maximum) noexcept;

// Checks the name of a coordinate frame, which may be empty: lowercase letters, digits, and '-', starting with
// a letter. Only a vector3 can have one, since the frames of an attitude are fixed. Fails with frame_mismatch.
Status check_frame(Property_type type, std::string_view frame) noexcept;

// Checks a definition on its own: path, default value, bounds, SI unit, and frame.
Status check_definition(const Property_definition& definition) noexcept;

} // namespace GAF

#endif
