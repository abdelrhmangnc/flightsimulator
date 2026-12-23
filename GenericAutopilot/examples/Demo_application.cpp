// Application assembly.
#include <Demo_application.h>

#include <GAF/configuration_xml/Configuration_loader.h>
#include <GAF/demo/Demo_components.h>
#include <GAF/desktop/Desktop_file_system.h>
#include <GAF/desktop/Desktop_services.h>
#include <GAF/runtime/System.h>
#include <GAF/simulation/Mock_services.h>
#include <GAF/simulation/Mock_vehicles.h>
#include <GAF/simulation/Replay.h>
#include <GAF/simulation/Simulated_time.h>

namespace GAF::Examples
{
namespace
{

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
    const Status demos{Demo::register_demo_components(registry, channels)};
    const Status mocks{Simulation::register_mock_vehicles(registry)};
    if (!demos.is_ok() || !mocks.is_ok())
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

} // namespace GAF::Examples
