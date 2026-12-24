// Export of a configuration as C++.
#include <Cpp_export.h>

namespace GAF::Examples
{
namespace
{

// As a string literal. The bytes of characters outside ASCII are kept.
std::string quoted(const std::string_view text)
{
    std::string result{"\""};
    for (const char character : text)
    {
        if ((character == '"') || (character == '\\'))
        {
            result.push_back('\\');
        }
        result.append((character == '\n') ? "\\n" : std::string(1U, character));
    }
    return result + "\"";
}

std::string number(const std::int64_t value)
{
    return std::to_string(value);
}

std::string number(const float64 value)
{
    Value_buffer buffer{};
    return std::string{to_text(Property_value{value}, buffer)};
}

std::string bound(const std::optional<float64>& value)
{
    return value.has_value() ? number(*value) : "std::nullopt";
}

std::string duration(const Duration value)
{
    return "Duration::from_ns(" + number(value.ns()) + ")";
}

std::string unit(const Unit& value)
{
    return "find_unit(" + quoted(value.symbol) + ").value()";
}

std::string property_type(const Property_type type)
{
    std::string_view name{"boolean"};
    switch (type)
    {
    case Property_type::boolean:
        break;
    case Property_type::int32:
        name = "int32";
        break;
    case Property_type::uint32:
        name = "uint32";
        break;
    case Property_type::int64:
        name = "int64";
        break;
    case Property_type::real64:
        name = "real64";
        break;
    case Property_type::text:
        name = "text";
        break;
    case Property_type::vector3:
        name = "vector3";
        break;
    case Property_type::attitude:
        name = "attitude";
        break;
    }
    return std::string{"Property_type::"}.append(name);
}

std::string access(const Access value)
{
    std::string_view name{"constant"};
    switch (value)
    {
    case Access::constant:
        break;
    case Access::owner_write:
        name = "owner_write";
        break;
    case Access::external_write:
        name = "external_write";
        break;
    case Access::framework_write:
        name = "framework_write";
        break;
    }
    return std::string{"Access::"}.append(name);
}

std::string property(const Property_definition& definition)
{
    Value_buffer buffer{};
    const std::string type{property_type(definition.type)};
    return "    system.properties.push_back({{" + quoted(definition.path) + ", " + type + ", " + unit(definition.unit) +
           ",\n        parse_value(" + type + ", " + quoted(to_text(definition.default_value, buffer)) + ").value(), " +
           bound(definition.minimum) + ", " + bound(definition.maximum) + ", " + access(definition.access) +
           ",\n        " + quoted(definition.description) + ", " + quoted(definition.frame) + "}, {}});\n";
}

std::string connections(const std::string_view list, const std::vector<Connection>& items)
{
    std::string text{};
    for (const Connection& item : items)
    {
        text.append("        component.").append(list).append(".push_back({");
        text += quoted(item.port) + ", " + quoted(item.property) + ", " + duration(item.max_age) + ", " +
                (item.delayed ? "true" : "false") + ", {}});\n";
    }
    return text;
}

std::string component(const Component_description& item)
{
    std::string text{"    {\n        Component_description component{};\n"};
    text += "        component.id = " + quoted(item.id) + ";\n";
    text += "        component.type = " + quoted(item.type) + ";\n";
    text += "        component.rate_hz = " + number(std::int64_t{item.rate_hz}) + ";\n";
    text += "        component.phase_ticks = " + number(std::int64_t{item.phase_ticks}) + ";\n";
    text += "        component.budget = " + duration(item.budget) + ";\n";
    text.append("        component.on_fault = Fault_policy::")
        .append((item.on_fault == Fault_policy::isolate_component) ? "isolate_component" : "shut_down_system")
        .append(";\n");
    for (const Parameter_setting& parameter : item.parameters)
    {
        text += "        component.parameters.push_back({" + quoted(parameter.name) + ", " + quoted(parameter.text) +
                ", " + quoted(parameter.unit) + ", {}});\n";
    }
    text += connections("inputs", item.inputs) + connections("outputs", item.outputs);
    for (const Order_constraint& constraint : item.order)
    {
        text += "        component.order.push_back({" + quoted(constraint.after) + ", {}});\n";
    }
    return text + "        system.components.push_back(component);\n    }\n";
}

std::string devices(const std::string_view list, const std::vector<Device_description>& items)
{
    std::string text{};
    for (const Device_description& item : items)
    {
        text.append("    vehicle.").append(list).append(".push_back({");
        text += quoted(item.id) + ", " + quoted(item.type) + ", {";
        for (const Channel_description& channel : item.channels)
        {
            text += "\n        {" + quoted(channel.name) + ", " + unit(channel.unit) + ", " + number(channel.minimum) +
                    ", " + number(channel.maximum) + "},";
        }
        text += "}, {}});\n";
    }
    return text;
}

std::string simulation(const Simulation_description& item)
{
    std::string text{"    system.simulation.clock = Clock_mode::"};
    text += (item.clock == Clock_mode::simulated) ? "simulated;\n" : "wall_clock;\n";
    text += "    system.simulation.duration = " + duration(item.duration) + ";\n";
    for (const Replay_description& replay : item.replays)
    {
        text +=
            "    system.simulation.replays.push_back({" + quoted(replay.id) + ", " + quoted(replay.file) + ", {}});\n";
    }
    return text;
}

std::string logging(const Logging_description& item)
{
    // The numbers of the severities are fixed, so they need no names here.
    std::string text{"    system.logging.minimum_severity = static_cast<Severity>("};
    text += number(static_cast<std::int64_t>(item.minimum_severity)) + "); // " +
            std::string{to_text(item.minimum_severity)} + "\n";
    text += "    system.logging.queue_capacity = " + number(std::int64_t{item.queue_capacity}) + ";\n";
    text += "    system.logging.output_directory = " + quoted(item.output_directory) + ";\n";
    for (const Recording_description& recording : item.recordings)
    {
        text += "    system.logging.recordings.push_back({" + quoted(recording.property) + ", " +
                number(std::int64_t{recording.rate_hz}) + ", {}});\n";
    }
    return text;
}

} // namespace

std::string to_cpp(const System_description& description)
{
    std::string text{
        "// Written by \"gaf_run --export-cpp\". Do not edit: change the XML files and export them again.\n"
        "// clang-format off\n"
        "#include <GAF/configuration/System_description.h>\n\n"
        "namespace GAF::Examples\n{\n\n"
        "System_description system_configuration()\n{\n"
        "    System_description system{};\n"};
    text += "    system.name = " + quoted(description.name) + ";\n";
    text += "    system.base_rate_hz = " + number(std::int64_t{description.base_rate_hz}) + ";\n";
    for (const Property_declaration& declaration : description.properties)
    {
        text += property(declaration.definition);
    }
    for (const Component_description& item : description.components)
    {
        text += component(item);
    }
    if (description.vehicle.has_value())
    {
        const Vehicle_description& vehicle{*description.vehicle};
        text += "    Vehicle_description& vehicle{system.vehicle.emplace()};\n";
        text += "    vehicle.id = " + quoted(vehicle.id) + ";\n    vehicle.type = " + quoted(vehicle.type) + ";\n";
        text += devices("sensors", vehicle.sensors) + devices("actuators", vehicle.actuators);
    }
    text += simulation(description.simulation) + logging(description.logging);
    const Diagnostics_description& diagnostics{description.diagnostics};
    text += "    system.diagnostics = {" + number(std::int64_t{diagnostics.event_queue_capacity}) + ", " +
            number(std::int64_t{diagnostics.external_write_capacity}) + ", " +
            number(std::int64_t{diagnostics.max_deadline_overruns}) + "};\n";
    for (const Communication_channel_description& channel : description.channels)
    {
        text += "    system.channels.push_back({" + quoted(channel.id) + ", " + quoted(channel.type) + ", " +
                number(std::int64_t{channel.capacity_bytes}) + ", {}});\n";
    }
    return text + "    return system;\n}\n\n} // namespace GAF::Examples\n";
}

} // namespace GAF::Examples
