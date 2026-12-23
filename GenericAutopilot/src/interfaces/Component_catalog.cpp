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
    return is_si(port.unit) ? check_frame(port.type, port.frame) : Status{Status_code::unit_mismatch};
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

template <typename Descriptor>
Span<const Descriptor> view_of(const std::vector<Descriptor>& descriptors) noexcept
{
    return Span<const Descriptor>{descriptors.data(), descriptors.size()};
}

} // namespace

Status Component_catalog::add(const Component_descriptor& descriptor)
{
    const Status status{check_descriptor(descriptor)};
    if (!status.is_ok())
    {
        return status;
    }
    const auto [entry, is_new] = entries_.try_emplace(std::string{descriptor.type_name});
    if (!is_new)
    {
        return Status{Status_code::already_exists};
    }
    Entry& stored{entry->second};
    stored.parameters.assign(descriptor.parameters.begin(), descriptor.parameters.end());
    stored.inputs.assign(descriptor.inputs.begin(), descriptor.inputs.end());
    stored.outputs.assign(descriptor.outputs.begin(), descriptor.outputs.end());
    stored.descriptor = {entry->first, view_of(stored.parameters), view_of(stored.inputs), view_of(stored.outputs)};
    return Status{};
}

const Component_descriptor* Component_catalog::find(const std::string_view type_name) const noexcept
{
    const auto found = entries_.find(type_name);
    return (found != entries_.end()) ? &found->second.descriptor : nullptr;
}

std::vector<std::string> Component_catalog::type_names() const
{
    std::vector<std::string> names{};
    names.reserve(entries_.size());
    for (const auto& entry : entries_)
    {
        names.push_back(entry.first);
    }
    return names;
}

} // namespace GAF
