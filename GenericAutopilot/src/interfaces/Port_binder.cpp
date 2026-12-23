// Port binding.
#include <GAF/interfaces/Port_binder.h>

#include <utility>

namespace GAF
{

Port_binder::Port_binder(Property_store& store,
                         const Component_descriptor& descriptor,
                         const Component_id owner,
                         Port_connections inputs,
                         Port_connections outputs)
    : store_{store}, descriptor_{descriptor}, owner_{owner}, inputs_{std::move(inputs)}, outputs_{std::move(outputs)}
{
}

Status Port_binder::start_binding(const std::string_view port_name,
                                  const Property_type type,
                                  const Span<const Port_descriptor> ports,
                                  Bound& bound,
                                  const Port_descriptor*& port)
{
    port = find_by_name(ports, port_name);
    if (port == nullptr)
    {
        return Status{Status_code::not_found};
    }
    if (port->type != type)
    {
        return Status{Status_code::type_mismatch};
    }
    // The key is the descriptor's name, which outlives this binder, unlike the argument.
    return bound.emplace(port->name, true).second ? Status{} : Status{Status_code::already_exists};
}

template <typename T>
Status Port_binder::bind(const std::string_view port_name, Input_port<T>& port)
{
    const Port_descriptor* descriptor{nullptr};
    const Status status{start_binding(port_name, type_for<T>(), descriptor_.inputs, bound_inputs_, descriptor)};
    if (!status.is_ok())
    {
        return status;
    }
    const auto connection = inputs_.find(port_name);
    if (connection == inputs_.end())
    {
        return descriptor->required ? Status{Status_code::unavailable_data} : Status{};
    }
    const Input_options options{descriptor->unit, connection->second.max_age, connection->second.delayed};
    const Result<Input_port<T>> resolved{store_.resolve_input<T>(connection->second.property, options)};
    if (resolved.is_ok())
    {
        port = resolved.value();
    }
    return resolved.status();
}

template <typename T>
Status Port_binder::bind(const std::string_view port_name, Output_port<T>& port)
{
    const Port_descriptor* descriptor{nullptr};
    const Status status{start_binding(port_name, type_for<T>(), descriptor_.outputs, bound_outputs_, descriptor)};
    if (!status.is_ok())
    {
        return status;
    }
    const auto connection = outputs_.find(port_name);
    if (connection == outputs_.end())
    {
        return descriptor->required ? Status{Status_code::unavailable_data} : Status{};
    }
    const Result<Output_port<T>> claimed{store_.claim_output<T>(connection->second.property, descriptor->unit, owner_)};
    if (claimed.is_ok())
    {
        port = claimed.value();
    }
    return claimed.status();
}

std::string_view Port_binder::first_unbound() const noexcept
{
    for (const Port_descriptor& port : descriptor_.inputs)
    {
        if (bound_inputs_.count(port.name) == 0U)
        {
            return port.name;
        }
    }
    for (const Port_descriptor& port : descriptor_.outputs)
    {
        if (bound_outputs_.count(port.name) == 0U)
        {
            return port.name;
        }
    }
    return std::string_view{};
}

// The complete list of supported types.
template Status Port_binder::bind(std::string_view, Input_port<bool>&);
template Status Port_binder::bind(std::string_view, Input_port<std::int32_t>&);
template Status Port_binder::bind(std::string_view, Input_port<std::uint32_t>&);
template Status Port_binder::bind(std::string_view, Input_port<std::int64_t>&);
template Status Port_binder::bind(std::string_view, Input_port<float64>&);
template Status Port_binder::bind(std::string_view, Input_port<Text>&);
template Status Port_binder::bind(std::string_view, Input_port<Vector3_value>&);
template Status Port_binder::bind(std::string_view, Input_port<Attitude_value>&);
template Status Port_binder::bind(std::string_view, Output_port<bool>&);
template Status Port_binder::bind(std::string_view, Output_port<std::int32_t>&);
template Status Port_binder::bind(std::string_view, Output_port<std::uint32_t>&);
template Status Port_binder::bind(std::string_view, Output_port<std::int64_t>&);
template Status Port_binder::bind(std::string_view, Output_port<float64>&);
template Status Port_binder::bind(std::string_view, Output_port<Text>&);
template Status Port_binder::bind(std::string_view, Output_port<Vector3_value>&);
template Status Port_binder::bind(std::string_view, Output_port<Attitude_value>&);

} // namespace GAF
