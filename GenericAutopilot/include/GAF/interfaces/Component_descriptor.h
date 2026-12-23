// Static contract of a component type. Configuration is checked against it before any component
// is constructed.
#ifndef GAF_INTERFACES_COMPONENT_DESCRIPTOR_H
#define GAF_INTERFACES_COMPONENT_DESCRIPTOR_H

#include <GAF/core/Span.h>
#include <GAF/core/Unit.h>
#include <GAF/properties/Property_value.h>

#include <optional>
#include <string_view>

namespace GAF
{

struct Parameter_descriptor
{
    std::string_view name{};
    Property_type type{Property_type::real64};
    Unit unit{};                                   // SI; configuration may use any unit of this dimension
    std::optional<Property_value> default_value{}; // absent means the parameter is required
    std::optional<float64> minimum{};
    std::optional<float64> maximum{};
};

struct Port_descriptor
{
    std::string_view name{};
    Property_type type{Property_type::real64};
    Unit unit{};
    bool required{true};
    // Coordinate frame of a vector3 (see GAF/core/Frames.h). The connected property must state the same one.
    // Empty accepts any frame, for components that treat all frames alike.
    std::string_view frame{};
};

// A view: the catalog keeps its own copy of the type name and of the arrays. The names inside the
// arrays are not copied, and must stay valid for as long as the catalog is used.
struct Component_descriptor
{
    std::string_view type_name{}; // value of the XML "type" attribute
    Span<const Parameter_descriptor> parameters{};
    Span<const Port_descriptor> inputs{};
    Span<const Port_descriptor> outputs{};
};

// Linear search by name. Null if there is no such entry.
template <typename Descriptor>
const Descriptor* find_by_name(const Span<const Descriptor> descriptors, const std::string_view name) noexcept
{
    for (const Descriptor& descriptor : descriptors)
    {
        if (descriptor.name == name)
        {
            return &descriptor;
        }
    }
    return nullptr;
}

} // namespace GAF

#endif
