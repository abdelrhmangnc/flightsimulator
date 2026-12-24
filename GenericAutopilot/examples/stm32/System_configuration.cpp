// Written by "gaf_run --export-cpp". Do not edit: change the XML files and export them again.
// clang-format off
#include <GAF/configuration/System_description.h>

namespace GAF::Examples
{

System_description system_configuration()
{
    System_description system{};
    system.name = "helicopter-hold";
    system.base_rate_hz = 100;
    system.properties.push_back({{"/target/height", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "30").value(), std::nullopt, std::nullopt, Access::constant,
        "", ""}, {}});
    system.properties.push_back({{"/target/heading", Property_type::real64, find_unit("rad").value(),
        parse_value(Property_type::real64, "-1.5").value(), std::nullopt, std::nullopt, Access::constant,
        "almost west", ""}, {}});
    system.properties.push_back({{"/demand/speed-forward", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "5").value(), std::nullopt, std::nullopt, Access::constant,
        "", ""}, {}});
    system.properties.push_back({{"/demand/speed-right", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::constant,
        "", ""}, {}});
    system.properties.push_back({{"/demand/climb-rate", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/demand/turn-rate", Property_type::real64, find_unit("rad/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/north", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/east", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/height", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/heading", Property_type::real64, find_unit("rad").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/velocity-north", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/velocity-east", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/climb-rate", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/true/rotor-speed", Property_type::real64, find_unit("1").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/north", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/east", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/height", Property_type::real64, find_unit("m").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/heading", Property_type::real64, find_unit("rad").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/velocity-north", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/velocity-east", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/climb-rate", Property_type::real64, find_unit("m/s").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    system.properties.push_back({{"/measured/rotor-speed", Property_type::real64, find_unit("1").value(),
        parse_value(Property_type::real64, "0").value(), std::nullopt, std::nullopt, Access::owner_write,
        "", ""}, {}});
    {
        Component_description component{};
        component.id = "height-hold";
        component.type = "simulation.height-hold";
        component.rate_hz = 20;
        component.phase_ticks = 0;
        component.budget = Duration::from_ns(0);
        component.on_fault = Fault_policy::shut_down_system;
        component.parameters.push_back({"time-constant", "4", "s", {}});
        component.inputs.push_back({"height", "/measured/height", Duration::from_ns(200000000), true, {}});
        component.inputs.push_back({"target", "/target/height", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"climb-rate", "/demand/climb-rate", Duration::from_ns(0), false, {}});
        system.components.push_back(component);
    }
    {
        Component_description component{};
        component.id = "heading-hold";
        component.type = "simulation.heading-hold";
        component.rate_hz = 20;
        component.phase_ticks = 0;
        component.budget = Duration::from_ns(0);
        component.on_fault = Fault_policy::shut_down_system;
        component.parameters.push_back({"time-constant", "4", "s", {}});
        component.inputs.push_back({"heading", "/measured/heading", Duration::from_ns(200000000), true, {}});
        component.inputs.push_back({"target", "/target/heading", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"turn-rate", "/demand/turn-rate", Duration::from_ns(0), false, {}});
        system.components.push_back(component);
    }
    {
        Component_description component{};
        component.id = "vehicle";
        component.type = "mock.helicopter";
        component.rate_hz = 100;
        component.phase_ticks = 0;
        component.budget = Duration::from_ns(0);
        component.on_fault = Fault_policy::shut_down_system;
        component.parameters.push_back({"response-time", "1", "s", {}});
        component.parameters.push_back({"spin-up-time", "10", "s", {}});
        component.inputs.push_back({"speed-forward", "/demand/speed-forward", Duration::from_ns(500000000), false, {}});
        component.inputs.push_back({"speed-right", "/demand/speed-right", Duration::from_ns(500000000), false, {}});
        component.inputs.push_back({"climb-rate", "/demand/climb-rate", Duration::from_ns(500000000), false, {}});
        component.inputs.push_back({"turn-rate", "/demand/turn-rate", Duration::from_ns(500000000), false, {}});
        component.outputs.push_back({"north", "/true/north", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"east", "/true/east", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"height", "/true/height", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"heading", "/true/heading", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"velocity-north", "/true/velocity-north", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"velocity-east", "/true/velocity-east", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"climb-rate", "/true/climb-rate", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"rotor-speed", "/true/rotor-speed", Duration::from_ns(0), false, {}});
        system.components.push_back(component);
    }
    {
        Component_description component{};
        component.id = "sensor";
        component.type = "mock.helicopter-sensor";
        component.rate_hz = 50;
        component.phase_ticks = 0;
        component.budget = Duration::from_ns(0);
        component.on_fault = Fault_policy::shut_down_system;
        component.parameters.push_back({"noise", "0.0001", "1", {}});
        component.parameters.push_back({"seed", "7", "1", {}});
        component.parameters.push_back({"dropout-interval", "500", "1", {}});
        component.inputs.push_back({"north", "/true/north", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"east", "/true/east", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"height", "/true/height", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"heading", "/true/heading", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"velocity-north", "/true/velocity-north", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"velocity-east", "/true/velocity-east", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"climb-rate", "/true/climb-rate", Duration::from_ns(0), false, {}});
        component.inputs.push_back({"rotor-speed", "/true/rotor-speed", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"north", "/measured/north", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"east", "/measured/east", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"height", "/measured/height", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"heading", "/measured/heading", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"velocity-north", "/measured/velocity-north", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"velocity-east", "/measured/velocity-east", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"climb-rate", "/measured/climb-rate", Duration::from_ns(0), false, {}});
        component.outputs.push_back({"rotor-speed", "/measured/rotor-speed", Duration::from_ns(0), false, {}});
        system.components.push_back(component);
    }
    Vehicle_description& vehicle{system.vehicle.emplace()};
    vehicle.id = "helicopter-1";
    vehicle.type = "helicopter";
    vehicle.sensors.push_back({"altimeter", "mock.sensor", {
        {"height", find_unit("m").value(), 0, 500},}, {}});
    vehicle.sensors.push_back({"tachometer", "mock.sensor", {
        {"rotor-speed", find_unit("rad/s").value(), 0, 41.8879020478639},}, {}});
    vehicle.actuators.push_back({"engine", "mock.actuator", {
        {"torque", find_unit("N.m").value(), 0, 500},}, {}});
    vehicle.actuators.push_back({"main-rotor", "mock.actuator", {
        {"collective", find_unit("rad").value(), 0, 0.2617993877991494},}, {}});
    vehicle.actuators.push_back({"tail-rotor", "mock.actuator", {
        {"pitch", find_unit("rad").value(), -0.17453292519943295, 0.3490658503988659},}, {}});
    system.simulation.clock = Clock_mode::simulated;
    system.simulation.duration = Duration::from_ns(60000000000);
    system.logging.minimum_severity = static_cast<Severity>(1); // info
    system.logging.queue_capacity = 32;
    system.logging.output_directory = "log/helicopter-hold";
    system.logging.recordings.push_back({"/target/height", 10, {}});
    system.logging.recordings.push_back({"/target/heading", 10, {}});
    system.logging.recordings.push_back({"/demand/climb-rate", 10, {}});
    system.logging.recordings.push_back({"/demand/turn-rate", 10, {}});
    system.logging.recordings.push_back({"/true/north", 10, {}});
    system.logging.recordings.push_back({"/true/east", 10, {}});
    system.logging.recordings.push_back({"/true/height", 10, {}});
    system.logging.recordings.push_back({"/true/heading", 10, {}});
    system.logging.recordings.push_back({"/true/velocity-north", 10, {}});
    system.logging.recordings.push_back({"/true/velocity-east", 10, {}});
    system.logging.recordings.push_back({"/true/climb-rate", 10, {}});
    system.logging.recordings.push_back({"/true/rotor-speed", 10, {}});
    system.logging.recordings.push_back({"/measured/north", 10, {}});
    system.logging.recordings.push_back({"/measured/east", 10, {}});
    system.logging.recordings.push_back({"/measured/height", 10, {}});
    system.logging.recordings.push_back({"/measured/heading", 10, {}});
    system.logging.recordings.push_back({"/measured/velocity-north", 10, {}});
    system.logging.recordings.push_back({"/measured/velocity-east", 10, {}});
    system.logging.recordings.push_back({"/measured/climb-rate", 10, {}});
    system.logging.recordings.push_back({"/measured/rotor-speed", 10, {}});
    system.diagnostics = {256, 16, 0};
    return system;
}

} // namespace GAF::Examples
