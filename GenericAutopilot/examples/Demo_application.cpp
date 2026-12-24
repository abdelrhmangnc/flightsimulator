// Application assembly.
#include <Cart.h>
#include <Cpp_export.h>
#include <Demo_application.h>
#include <Position_switch.h>

#include <GAF/configuration/Configuration_validator.h>
#include <GAF/configuration_xml/Configuration_loader.h>
#include <GAF/demo/Demo_components.h>
#include <GAF/desktop/Desktop_file_system.h>
#include <GAF/desktop/Desktop_services.h>
#ifdef GAF_JSBSIM_DATA_DIRECTORY
#include <GAF/jsbsim/Jsbsim_vehicle.h>
#endif
#include <GAF/runtime/System.h>
#include <GAF/simulation/Hold_controllers.h>
#include <GAF/simulation/Mock_services.h>
#include <GAF/simulation/Mock_vehicles.h>
#include <GAF/simulation/Replay.h>
#include <GAF/simulation/Simulated_time.h>

namespace GAF::Examples
{
namespace
{

// This is where to add your own component types.
Status register_components(Component_registry& registry, HAL::Byte_channels& channels, std::ostream& output)
{
    Status result{};
    for (const Status status :
         {Demo::register_demo_components(registry, channels), Simulation::register_mock_vehicles(registry),
          Simulation::register_hold_controllers(registry), Tutorial::register_position_switch(registry),
          Tutorial::register_cart(registry)})
    {
        result = result.is_ok() ? status : result;
    }
#ifdef GAF_JSBSIM_DATA_DIRECTORY
    if (result.is_ok())
    {
        result = Jsbsim::register_airplane(registry, GAF_JSBSIM_DATA_DIRECTORY,
                                           [&output](const std::string& message) { output << message << '\n'; });
    }
#else
    static_cast<void>(output); // only JSBSim has messages to show
#endif
    return result;
}

std::string text_of(const std::optional<float64>& bound)
{
    Value_buffer buffer{};
    return bound.has_value() ? std::string{to_text(Property_value{*bound}, buffer)} : "";
}

void list_ports(const Span<const Port_descriptor> ports, const std::string_view direction, std::ostream& output)
{
    for (const Port_descriptor& port : ports)
    {
        output << "| " << direction << " | `" << port.name << "` | " << to_text(port.type)
               << (port.frame.empty() ? "" : ", ") << port.frame << " | " << port.unit.symbol << " | "
               << (port.required ? "required" : "optional") << " | | |\n";
    }
}

Exit_code refuse(const Configuration_report& report, std::ostream& output)
{
    output << "The configuration is not valid:\n";
    for (const Configuration_issue& issue : report)
    {
        output << "  " << to_text(issue) << '\n';
    }
    return Exit_code::invalid_configuration;
}

void print_vehicle(const Vehicle_description& vehicle, std::ostream& output)
{
    output << "Vehicle: " << vehicle.id << " (" << vehicle.type << ")\n";
    const Simulation::Described_actuators actuators{vehicle};
    for (const HAL::Channel_descriptor& actuator : actuators.actuators())
    {
        output << "  actuator " << actuator.name << ": " << actuator.minimum << " to " << actuator.maximum << ' '
               << actuator.unit.symbol << " (metadata only)\n";
    }
}

} // namespace

Exit_code run(const Options& options, std::ostream& output)
{
    // Load.
    Desktop::Desktop_file_system files{};
    Configuration_report report{};
    Result<System_description> loaded{
        load_configuration(files, options.configuration_file, options.schema_directory, report)};
    if (!loaded.is_ok())
    {
        return refuse(report, output);
    }
    System_description& description{loaded.value()};

    // Make every component type available. Configuration decides which ones are used.
    HAL::Byte_channels channels{Simulation::create_channels(description.channels, report)};
    Component_registry registry{};
    const std::size_t separator{options.configuration_file.rfind('/')};
    const std::string directory{
        (separator == std::string::npos) ? "" : options.configuration_file.substr(0U, separator + 1U)};
    const Status replays{Simulation::register_replays(registry, files, directory, description, report)};
    if (!register_components(registry, channels, output).is_ok())
    {
        output << "Component registration failed.\n";
        return Exit_code::run_failed;
    }
    if (!replays.is_ok() || !report.empty())
    {
        return refuse(report, output);
    }

    // Choose the platform services.
    Simulation::Simulated_time simulated_time{};
    Desktop::Steady_time steady_time{};
    Desktop::Steady_stopwatch stopwatch{};
    const bool is_simulated{description.simulation.clock == Clock_mode::simulated};
    HAL::Time_service& time{is_simulated ? static_cast<HAL::Time_service&>(simulated_time)
                                         : static_cast<HAL::Time_service&>(steady_time)};
    const std::string log_path{options.output_directory.empty() ? description.logging.output_directory
                                                                : options.output_directory};
    Desktop::Desktop_output_directory logs{log_path};

    // Run.
    System system{Services{time, stopwatch, &logs}};
    if (!system.configure(description, registry, report).is_ok())
    {
        return refuse(report, output);
    }
    if (system.configured_ticks() == 0)
    {
        output << "Set duration-ms in the simulation file: this program has no way to stop an endless run.\n";
        return Exit_code::invalid_configuration;
    }
    output << "System: " << description.name << '\n';
    if (description.vehicle.has_value())
    {
        print_vehicle(*description.vehicle, output);
    }
    Status status{system.initialize()};
    if (status.is_ok())
    {
        status = system.start();
    }
    if (status.is_ok())
    {
        status = system.run(system.configured_ticks());
    }
    const System_state final_state{system.state()};
    system.shut_down();

    // Report.
    output << "Ticks completed: " << system.tick() << " of " << system.configured_ticks() << '\n';
    output << "Warnings: " << system.events()->count(Severity::warning)
           << ", errors: " << system.events()->count(Severity::error) + system.events()->count(Severity::fatal) << '\n';
    output << "Logs: " << log_path << '\n';
    if (!status.is_ok())
    {
        output << "The run stopped early (" << to_text(status.code()) << "), system " << to_text(final_state)
               << ". See events.csv.\n";
    }
    if (!system.log_status().is_ok())
    {
        output << "The logs are incomplete (" << to_text(system.log_status().code()) << ").\n";
    }
    return (status.is_ok() && system.log_status().is_ok()) ? Exit_code::success : Exit_code::run_failed;
}

Exit_code export_cpp(const Options& options, std::ostream& output)
{
    Desktop::Desktop_file_system files{};
    Configuration_report report{};
    const Result<System_description> loaded{
        load_configuration(files, options.configuration_file, options.schema_directory, report)};
    if (!loaded.is_ok())
    {
        return refuse(report, output);
    }
    const System_description& description{loaded.value()};
    if (!description.simulation.replays.empty())
    {
        output << "A replay reads a file, so this configuration cannot be exported.\n";
        return Exit_code::invalid_configuration;
    }
    HAL::Byte_channels channels{Simulation::create_channels(description.channels, report)};
    Component_registry registry{};
    if (!register_components(registry, channels, output).is_ok())
    {
        output << "Component registration failed.\n";
        return Exit_code::run_failed;
    }
    if (!validate(description, registry.catalog(), report).is_ok() || !report.empty())
    {
        return refuse(report, output);
    }
    output << to_cpp(description);
    return Exit_code::success;
}

Exit_code list_components(std::ostream& output)
{
    HAL::Byte_channels channels{};
    Component_registry registry{};
    if (!register_components(registry, channels, output).is_ok())
    {
        output << "Component registration failed.\n";
        return Exit_code::run_failed;
    }
    for (const std::string& name : registry.catalog().type_names())
    {
        const Component_descriptor& type{*registry.catalog().find(name)};
        output << "\n## " << name
               << "\n\n| | Name | Type | Unit | Default | Minimum | Maximum |\n|---|---|---|---|---|---|---|\n";
        list_ports(type.inputs, "Input", output);
        list_ports(type.outputs, "Output", output);
        for (const Parameter_descriptor& parameter : type.parameters)
        {
            Value_buffer buffer{};
            output << "| Parameter | `" << parameter.name << "` | " << to_text(parameter.type) << " | "
                   << parameter.unit.symbol << " | "
                   << (parameter.default_value.has_value() ? to_text(*parameter.default_value, buffer) : "required")
                   << " | " << text_of(parameter.minimum) << " | " << text_of(parameter.maximum) << " |\n";
        }
    }
    return Exit_code::success;
}

} // namespace GAF::Examples
