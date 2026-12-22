// Storage and consistency checks for component contracts.
#include <GAF/interfaces/Component_catalog.h>
#include <GAF/properties/Property_definition.h>

namespace GAF
{
namespace
{

template <typename Descriptor>
bool has_duplicate_name(const Span<const Descriptor> descriptors) noexcept
{
    for (const Descriptor& descriptor : descriptors)
    {
        // The search returns the first match, so a later duplicate finds an entry other than itself.
        if (find_by_name(descriptors, descriptor.name) != &descriptor)
        {
            return true;
        }
    }
    return false;
}

Status check_parameter(const Parameter_descriptor& parameter) noexcept
{
    if (parameter.name.empty())
    {
        return Status{Status_code::invalid_argument};
    }
    if (!is_si(parameter.unit))
    {
        return Status{Status_code::unit_mismatch};
    }
    if (!parameter.default_value.has_value())
    {
        return Status{};
    }
    if (type_of(*parameter.default_value) != parameter.type)
    {
        return Status{Status_code::type_mismatch};
    }
    return check_value(*parameter.default_value, parameter.minimum, parameter.maximum);
}

Status check_port(const Port_descriptor& port) noexcept
{
    if (port.name.empty())
    {
        return Status{Status_code::invalid_argument};
    }
    return is_si(port.unit) ? Status{} : Status{Status_code::unit_mismatch};
}

Status check_descriptor(const Component_descriptor& descriptor) noexcept
{
    if (descriptor.type_name.empty())
    {
        return Status{Status_code::invalid_argument};
    }
    if (has_duplicate_name(descriptor.parameters) || has_duplicate_name(descriptor.inputs) ||
        has_duplicate_name(descriptor.outputs))
    {
        return Status{Status_code::already_exists};
    }
    for (const Parameter_descriptor& parameter : descriptor.parameters)
    {
        const Status status{check_parameter(parameter)};
        if (!status.is_ok())
        {
            return status;
        }
    }
    for (const Span<const Port_descriptor> ports : {descriptor.inputs, descriptor.outputs})
    {
        for (const Port_descriptor& port : ports)
        {
            const Status status{check_port(port)};
            if (!status.is_ok())
            {
                return status;
            }
        }
    }
    return Status{};
}

} // namespace

Status Component_catalog::add(const Component_descriptor& descriptor)
{
    const Status status{check_descriptor(descriptor)};
    if (!status.is_ok())
    {
        return status;
    }
    if (find(descriptor.type_name) != nullptr)
    {
        return Status{Status_code::already_exists};
    }
    descriptors_.push_back(descriptor);
    return Status{};
}

const Component_descriptor* Component_catalog::find(const std::string_view type_name) const noexcept
{
    for (const Component_descriptor& descriptor : descriptors_)
    {
        if (descriptor.type_name == type_name)
        {
            return &descriptor;
        }
    }
    return nullptr;
}

} // namespace GAF
