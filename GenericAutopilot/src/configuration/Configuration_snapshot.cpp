// Snapshot text.
#include <GAF/configuration/Configuration_snapshot.h>

namespace GAF
{
namespace
{

std::string number(const std::int64_t value)
{
    return std::to_string(value);
}

std::string value_text(const Property_value& value)
{
    Value_buffer buffer{};
    return std::string{to_text(value, buffer)};
}

std::string_view access_text(const Access access) noexcept
{
    std::string_view text{"unknown"};
    switch (access)
    {
    case Access::constant:
        text = "constant";
        break;
    case Access::owner_write:
        text = "component";
        break;
    case Access::external_write:
        text = "external";
        break;
    case Access::framework_write:
        text = "framework";
        break;
    }
    return text;
}

// Joins the parts with spaces and ends the line.
void add_line(std::string& text, const std::initializer_list<std::string_view> parts)
{
    std::string_view separator{""};
    for (const std::string_view part : parts)
    {
        text.append(separator).append(part);
        separator = " ";
    }
    text.append("\n");
}

void add_component(std::string& text, const Component_description& component, const Component_catalog& catalog)
{
    add_line(text,
             {"component", component.id, "type", component.type, "rate-hz", number(component.rate_hz), "phase-ticks",
              number(component.phase_ticks), "budget-ns", number(component.budget.ns()), "on-fault",
              (component.on_fault == Fault_policy::isolate_component) ? "isolate-component" : "shut-down-system"});
    const Component_descriptor* const descriptor{catalog.find(component.type)};
    Configuration_report ignored{}; // empty, because the description is valid
    if (descriptor != nullptr)
    {
        const Result<Parameter_set> parameters{resolve_parameters(component, *descriptor, ignored)};
        for (const Parameter_descriptor& parameter : descriptor->parameters)
        {
            const Property_value* const value{parameters.is_ok() ? parameters.value().find(parameter.name) : nullptr};
            add_line(text, {"  parameter", parameter.name, (value != nullptr) ? value_text(*value) : "missing",
                            parameter.unit.symbol});
        }
    }
    for (const Connection& input : component.inputs)
    {
        add_line(text, {"  input", input.port, input.property, "max-age-ns", number(input.max_age.ns()),
                        input.delayed ? "delayed" : "immediate"});
    }
    for (const Connection& output : component.outputs)
    {
        add_line(text, {"  output", output.port, output.property});
    }
    for (const Order_constraint& constraint : component.order)
    {
        add_line(text, {"  after", constraint.after});
    }
}

void add_devices(std::string& text, const std::string_view kind, const std::vector<Device_description>& devices)
{
    for (const Device_description& device : devices)
    {
        add_line(text, {kind, device.id, "type", device.type});
        for (const Channel_description& channel : device.channels)
        {
            add_line(text,
                     {"  channel", channel.name, channel.unit.symbol, "min",
                      value_text(Property_value{channel.minimum}), "max", value_text(Property_value{channel.maximum})});
        }
    }
}

} // namespace

std::int64_t checksum(const std::string_view data) noexcept
{
    constexpr std::int64_t modulus{65521};
    constexpr std::int64_t high_half{65536};
    std::int64_t a{1};
    std::int64_t b{0};
    for (const char c : data)
    {
        a = (a + std::int64_t{static_cast<std::uint8_t>(c)}) % modulus;
        b = (b + a) % modulus;
    }
    return (b * high_half) + a;
}

Input_file describe_file(const std::string& path, const std::string_view content)
{
    return Input_file{path, static_cast<std::int64_t>(content.size()), checksum(content)};
}

std::string
describe(const System_description& system, const Component_catalog& catalog, const std::vector<std::size_t>& sequence)
{
    std::string text{};
    add_line(text, {"system", system.name, "base-rate-hz", number(system.base_rate_hz)});
    for (const Input_file& file : system.input_files)
    {
        add_line(text, {"input-file", file.path, "bytes", number(file.bytes), "adler32", number(file.checksum)});
    }
    add_line(text, {"clock", (system.simulation.clock == Clock_mode::simulated) ? "simulated" : "wall-clock",
                    "duration-ns", number(system.simulation.duration.ns())});
    for (const Replay_description& replay : system.simulation.replays)
    {
        add_line(text, {"replay", replay.id, replay.file});
    }
    add_line(text, {"diagnostics event-queue-capacity", number(system.diagnostics.event_queue_capacity),
                    "external-write-capacity", number(system.diagnostics.external_write_capacity),
                    "max-deadline-overruns", number(system.diagnostics.max_deadline_overruns)});
    add_line(text, {"logging min-severity", to_text(system.logging.minimum_severity), "queue-capacity",
                    number(system.logging.queue_capacity)});
    for (const Recording_description& recording : system.logging.recordings)
    {
        add_line(text, {"record", recording.property, "rate-hz", number(recording.rate_hz)});
    }
    for (const Communication_channel_description& channel : system.channels)
    {
        add_line(text, {"channel", channel.id, "type", channel.type, "capacity-bytes", number(channel.capacity_bytes)});
    }
    if (system.vehicle.has_value())
    {
        add_line(text, {"vehicle", system.vehicle->id, "type", system.vehicle->type});
        add_devices(text, "sensor", system.vehicle->sensors);
        add_devices(text, "actuator", system.vehicle->actuators);
    }
    for (const Property_declaration& property : system.properties)
    {
        const Property_definition& definition{property.definition};
        add_line(text,
                 {"property", definition.path, to_text(definition.type), definition.unit.symbol, "written-by",
                  access_text(definition.access), "default", value_text(definition.default_value), "min",
                  definition.minimum.has_value() ? value_text(Property_value{*definition.minimum}) : "none", "max",
                  definition.maximum.has_value() ? value_text(Property_value{*definition.maximum}) : "none", "frame",
                  definition.frame.empty() ? std::string_view{"none"} : std::string_view{definition.frame}});
    }
    add_line(text, {"components in execution order:"});
    for (const std::size_t index : sequence)
    {
        add_component(text, system.components[index], catalog);
    }
    return text;
}

} // namespace GAF
