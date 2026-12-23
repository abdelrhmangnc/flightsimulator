// Semantic validation of a system description.
#include <GAF/configuration/Configuration_validator.h>

#include <limits>
#include <map>
#include <set>

namespace GAF
{
namespace
{

std::string quoted(const std::string_view text)
{
    return "'" + std::string{text} + "'";
}

void add(Configuration_report& report, const Status_code code, const Source_location& where, std::string message)
{
    report.push_back({code, where, std::move(message)});
}

std::string explain_definition(const Property_definition& definition, const Status_code code)
{
    switch (code)
    {
    case Status_code::type_mismatch:
        return "default value is not of type " + std::string{to_text(definition.type)};
    case Status_code::unit_mismatch:
        return "unit " + quoted(definition.unit.symbol) + " is not an SI unit; properties are stored in SI";
    case Status_code::frame_mismatch:
        return "frame " + quoted(definition.frame) + " is malformed, or stated for a type other than vector3";
    case Status_code::out_of_range:
        return (definition.type == Property_type::attitude) ? "default value is not a unit quaternion"
                                                            : "default value is outside its own bounds";
    case Status_code::not_finite:
        return "default value or bound is not finite";
    default:
        return is_valid_path(definition.path) ? "bounds are inconsistent, inexact, or not allowed for this type"
                                              : "path is malformed";
    }
}

class Validator
{
public:
    Validator(const System_description& system, const Component_catalog& catalog, Configuration_report& report)
        : system_{system}, catalog_{catalog}, report_{report}, framework_properties_{framework_properties(system)}
    {
        for (const Property_definition& property : framework_properties_)
        {
            properties_.emplace(property.path, &property);
        }
    }

    void run()
    {
        check_settings();
        check_properties();
        collect_components();
        for (const Component_description& component : system_.components)
        {
            check_schedule(component);
            check_contract(component);
        }
        check_readers_have_writers();
        check_recordings();
        check_vehicle();
        static_cast<void>(order_components(system_, report_)); // a cycle is added to the report
    }

private:
    // The schemas check these limits too, but a description built in code has not passed a schema.
    void check_settings()
    {
        constexpr std::int32_t largest_rate{1'000'000};
        constexpr std::int32_t largest_capacity{16'777'216};
        check_range("base rate", system_.base_rate_hz, 1, largest_rate);
        check_range("event queue capacity", system_.diagnostics.event_queue_capacity, 1, largest_capacity);
        check_range("external write capacity", system_.diagnostics.external_write_capacity, 1, largest_capacity);
        check_range("log queue capacity", system_.logging.queue_capacity, 1, largest_capacity);
        check_range("overrun limit", system_.diagnostics.max_deadline_overruns, 0,
                    std::numeric_limits<std::int32_t>::max());
        if (system_.simulation.duration.ns() < 0)
        {
            add(report_, Status_code::out_of_range, {}, "duration is negative");
        }
    }

    void check_range(const std::string& name,
                     const std::int32_t value,
                     const std::int32_t minimum,
                     const std::int32_t maximum)
    {
        if ((value < minimum) || (value > maximum))
        {
            add(report_, Status_code::out_of_range, {},
                name + " of " + std::to_string(value) + " is not between " + std::to_string(minimum) + " and " +
                    std::to_string(maximum));
        }
    }

    void check_properties()
    {
        for (const Property_declaration& property : system_.properties)
        {
            const Status status{check_definition(property.definition)};
            if (!status.is_ok())
            {
                add(report_, status.code(), property.where,
                    "property " + quoted(property.definition.path) + ": " +
                        explain_definition(property.definition, status.code()));
            }
            if (!properties_.emplace(property.definition.path, &property.definition).second)
            {
                add(report_, Status_code::already_exists, property.where,
                    "property " + quoted(property.definition.path) + " is already defined");
            }
        }
    }

    void collect_components()
    {
        for (const Component_description& component : system_.components)
        {
            if (!component_ids_.insert(component.id).second)
            {
                add(report_, Status_code::already_exists, component.where,
                    "component id " + quoted(component.id) + " is already used");
            }
        }
    }

    void check_schedule(const Component_description& component)
    {
        const std::string subject{"component " + quoted(component.id)};
        if ((component.rate_hz <= 0) || (system_.base_rate_hz <= 0) ||
            ((system_.base_rate_hz % component.rate_hz) != 0))
        {
            add(report_, Status_code::invalid_configuration, component.where,
                subject + " rate of " + std::to_string(component.rate_hz) + " Hz does not divide the base rate of " +
                    std::to_string(system_.base_rate_hz) + " Hz exactly");
        }
        else
        {
            const std::int32_t divider{system_.base_rate_hz / component.rate_hz};
            if ((component.phase_ticks < 0) || (component.phase_ticks >= divider))
            {
                add(report_, Status_code::out_of_range, component.where,
                    subject + " phase must be less than its period of " + std::to_string(divider) + " ticks");
            }
            if ((component.budget.ns() < 0) || (component.budget.ns() > tick_time(1, system_.base_rate_hz).ns()))
            {
                add(report_, Status_code::out_of_range, component.where,
                    subject + " time budget is negative or longer than one base tick");
            }
        }
        for (const Order_constraint& constraint : component.order)
        {
            if (component_ids_.count(constraint.after) == 0U)
            {
                add(report_, Status_code::not_found, constraint.where,
                    subject + " must run after unknown component " + quoted(constraint.after));
            }
        }
    }

    void check_contract(const Component_description& component)
    {
        const Component_descriptor* const descriptor{catalog_.find(component.type)};
        if (descriptor == nullptr)
        {
            add(report_, Status_code::not_found, component.where,
                "component " + quoted(component.id) + " has unknown type " + quoted(component.type));
        }
        else
        {
            static_cast<void>(resolve_parameters(component, *descriptor, report_)); // problems are added to the report
            check_ports(component, component.inputs, descriptor->inputs, "input");
            check_ports(component, component.outputs, descriptor->outputs, "output");
        }
        for (const Connection& output : component.outputs)
        {
            check_writer(component, output);
        }
    }

    void check_ports(const Component_description& component,
                     const std::vector<Connection>& connections,
                     const Span<const Port_descriptor> ports,
                     const std::string& direction)
    {
        const std::string subject{"component " + quoted(component.id) + ": " + direction + " "};
        std::set<std::string_view> connected{};
        for (const Connection& connection : connections)
        {
            if (!connected.insert(connection.port).second)
            {
                add(report_, Status_code::already_exists, connection.where,
                    subject + quoted(connection.port) + " is connected twice");
            }
            if (connection.max_age.ns() < 0)
            {
                add(report_, Status_code::out_of_range, connection.where,
                    subject + quoted(connection.port) + " has a negative maximum age");
            }
            const Port_descriptor* const port{find_by_name(ports, connection.port)};
            if (port == nullptr)
            {
                add(report_, Status_code::not_found, connection.where,
                    subject + quoted(connection.port) + " does not exist on type " + quoted(component.type));
            }
            else
            {
                check_connection(connection, *port, subject);
            }
        }
        for (const Port_descriptor& port : ports)
        {
            if (port.required && (connected.count(port.name) == 0U))
            {
                add(report_, Status_code::not_found, component.where,
                    subject + quoted(port.name) + " is required but not connected");
            }
        }
    }

    void check_connection(const Connection& connection, const Port_descriptor& port, const std::string& subject)
    {
        const auto found = properties_.find(connection.property);
        if (found == properties_.end())
        {
            add(report_, Status_code::not_found, connection.where,
                subject + quoted(port.name) + " refers to undefined property " + quoted(connection.property));
            return;
        }
        const Property_definition& property{*found->second};
        if (property.type != port.type)
        {
            add(report_, Status_code::type_mismatch, connection.where,
                subject + quoted(port.name) + " has type " + std::string{to_text(port.type)} + " but property " +
                    quoted(property.path) + " has type " + std::string{to_text(property.type)});
        }
        else if (!port.frame.empty() && (property.frame != port.frame))
        {
            add(report_, Status_code::frame_mismatch, connection.where,
                subject + quoted(port.name) + " has coordinate frame " + quoted(port.frame) + " but property " +
                    quoted(property.path) +
                    (property.frame.empty() ? " does not state its frame" : " has frame " + quoted(property.frame)));
        }
        else
        {
            // The same type, and no contradiction about the frame.
        }
        if (!is_same_dimension(property.unit, port.unit))
        {
            add(report_, Status_code::unit_mismatch, connection.where,
                subject + quoted(port.name) + " has unit " + quoted(port.unit.symbol) + " but property " +
                    quoted(property.path) + " has unit " + quoted(property.unit.symbol));
        }
    }

    void check_writer(const Component_description& component, const Connection& output)
    {
        const auto writer = writers_.emplace(output.property, component.id);
        if (!writer.second)
        {
            add(report_, Status_code::already_exists, output.where,
                "property " + quoted(output.property) + " is already written by component " +
                    quoted(writer.first->second));
        }
        const auto property = properties_.find(output.property);
        if ((property != properties_.end()) && (property->second->access != Access::owner_write))
        {
            add(report_, Status_code::permission_denied, output.where,
                "component " + quoted(component.id) + " cannot write property " + quoted(output.property) +
                    ", which is constant, set from outside, or written by the framework");
        }
    }

    void check_readers_have_writers()
    {
        for (const Component_description& component : system_.components)
        {
            for (const Connection& input : component.inputs)
            {
                const auto property = properties_.find(input.property);
                if ((property != properties_.end()) && (property->second->access == Access::owner_write) &&
                    (writers_.count(input.property) == 0U))
                {
                    add(report_, Status_code::unavailable_data, input.where,
                        "component " + quoted(component.id) + " reads property " + quoted(input.property) +
                            ", which no component writes");
                }
            }
        }
    }

    void check_recordings()
    {
        for (const Recording_description& recording : system_.logging.recordings)
        {
            if (properties_.count(recording.property) == 0U)
            {
                add(report_, Status_code::not_found, recording.where,
                    "recording refers to undefined property " + quoted(recording.property));
            }
            if ((recording.rate_hz <= 0) || ((system_.base_rate_hz % recording.rate_hz) != 0))
            {
                add(report_, Status_code::invalid_configuration, recording.where,
                    "recording rate of " + std::to_string(recording.rate_hz) + " Hz does not divide the base rate of " +
                        std::to_string(system_.base_rate_hz) + " Hz exactly");
            }
        }
    }

    void check_vehicle()
    {
        if (!system_.vehicle.has_value())
        {
            return;
        }
        for (const std::vector<Device_description>* const devices :
             {&system_.vehicle->sensors, &system_.vehicle->actuators})
        {
            for (const Device_description& device : *devices)
            {
                for (const Channel_description& channel : device.channels)
                {
                    if (channel.minimum > channel.maximum)
                    {
                        add(report_, Status_code::out_of_range, device.where,
                            "device " + quoted(device.id) + ": channel " + quoted(channel.name) +
                                " has a minimum above its maximum");
                    }
                }
            }
        }
    }

    const System_description& system_;
    const Component_catalog& catalog_;
    Configuration_report& report_;
    std::vector<Property_definition> framework_properties_;
    std::map<std::string, const Property_definition*, std::less<>> properties_{};
    std::set<std::string> component_ids_{};
    std::map<std::string, std::string> writers_{}; // property path to component id
};

// Applies the setting's unit. Only float64 values and vectors are scaled: scaling an integer could round it.
Status convert_units(const Parameter_setting& setting, const Parameter_descriptor& descriptor, Property_value& value)
{
    const Result<Unit> unit{find_unit(setting.unit)};
    if (!unit.is_ok() || !is_same_dimension(unit.value(), descriptor.unit))
    {
        return Status{Status_code::unit_mismatch};
    }
    float64* const number{std::get_if<float64>(&value)};
    if (number != nullptr)
    {
        *number = to_si(unit.value(), *number);
        return Status{};
    }
    Vector3_value* const vector{std::get_if<Vector3_value>(&value)};
    if (vector != nullptr)
    {
        *vector = {to_si(unit.value(), vector->x), to_si(unit.value(), vector->y), to_si(unit.value(), vector->z)};
        return Status{};
    }
    return is_si(unit.value()) ? Status{} : Status{Status_code::unit_mismatch};
}

// Parses the text, applies the unit, and checks the bounds.
Result<Property_value> convert(const Parameter_setting& setting, const Parameter_descriptor& descriptor)
{
    Result<Property_value> value{parse_value(descriptor.type, setting.text)};
    if (!value.is_ok())
    {
        return value;
    }
    Status status{convert_units(setting, descriptor, value.value())};
    if (status.is_ok())
    {
        status = check_value(value.value(), descriptor.minimum, descriptor.maximum);
    }
    return status.is_ok() ? value : Result<Property_value>{status.code()};
}

std::string
explain_parameter(const Parameter_setting& setting, const Parameter_descriptor& descriptor, const Status_code code)
{
    switch (code)
    {
    case Status_code::unit_mismatch:
        return "unit " + quoted(setting.unit) + " cannot be used where " + quoted(descriptor.unit.symbol) +
               " is expected";
    case Status_code::out_of_range:
        return "value " + quoted(setting.text) +
               ((descriptor.type == Property_type::attitude) ? " is not a unit quaternion"
                                                             : " is outside the allowed range");
    default:
        return "value " + quoted(setting.text) + " is not a valid " + std::string{to_text(descriptor.type)};
    }
}

} // namespace

Result<Parameter_set> resolve_parameters(const Component_description& component,
                                         const Component_descriptor& descriptor,
                                         Configuration_report& report)
{
    const std::size_t issues_before{report.size()};
    const std::string subject{"component " + quoted(component.id) + ": parameter "};
    Parameter_set parameters{};
    std::set<std::string_view> given{};
    for (const Parameter_setting& setting : component.parameters)
    {
        const Parameter_descriptor* const parameter{find_by_name(descriptor.parameters, setting.name)};
        if (parameter == nullptr)
        {
            add(report, Status_code::not_found, setting.where,
                subject + quoted(setting.name) + " does not exist on type " + quoted(component.type));
        }
        else
        {
            if (!given.insert(setting.name).second)
            {
                add(report, Status_code::already_exists, setting.where,
                    subject + quoted(setting.name) + " is set twice");
            }
            const Result<Property_value> value{convert(setting, *parameter)};
            if (value.is_ok())
            {
                parameters.set(setting.name, value.value());
            }
            else
            {
                const Status_code code{value.status().code()};
                add(report, code, setting.where,
                    subject + quoted(setting.name) + ": " + explain_parameter(setting, *parameter, code));
            }
        }
    }
    for (const Parameter_descriptor& parameter : descriptor.parameters)
    {
        if (given.count(parameter.name) == 0U)
        {
            if (parameter.default_value.has_value())
            {
                parameters.set(std::string{parameter.name}, *parameter.default_value);
            }
            else
            {
                add(report, Status_code::not_found, component.where,
                    subject + quoted(parameter.name) + " is required but not set");
            }
        }
    }
    return (report.size() == issues_before) ? Result<Parameter_set>{std::move(parameters)}
                                            : Result<Parameter_set>{Status_code::invalid_configuration};
}

std::string component_status_path(const std::string& component_id)
{
    return "/components/" + component_id + "/status";
}

std::vector<Property_definition> framework_properties(const System_description& system)
{
    const auto define =
        [](std::string path, const std::string_view unit, const Property_value& value, std::string description)
    {
        Property_definition definition{};
        definition.path = std::move(path);
        definition.type = type_of(value);
        definition.unit = find_unit(unit).value();
        definition.default_value = value;
        definition.access = Access::framework_write;
        definition.description = std::move(description);
        return definition;
    };
    std::vector<Property_definition> properties{
        define("/simulation/time", "s", 0.0, "time since the start of the run"),
        define("/simulation/tick", "1", std::int64_t{0}, "base tick number"),
        define("/simulation/status", "1", std::uint32_t{0U}, "System_state"),
        define("/diagnostics/error-count", "1", std::int64_t{0}, "events of severity error or fatal"),
    };
    std::set<std::string> ids{};
    for (const Component_description& component : system.components)
    {
        if (ids.insert(component.id).second)
        {
            properties.push_back(
                define(component_status_path(component.id), "1", std::uint32_t{0U}, "Component_state"));
        }
    }
    return properties;
}

Status validate(const System_description& system, const Component_catalog& catalog, Configuration_report& report)
{
    const std::size_t issues_before{report.size()};
    Validator{system, catalog, report}.run();
    return (report.size() == issues_before) ? Status{} : Status{Status_code::invalid_configuration};
}

} // namespace GAF
