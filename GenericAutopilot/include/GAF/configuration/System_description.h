// Complete configuration as plain data. Nothing here depends on XML.
#ifndef GAF_CONFIGURATION_SYSTEM_DESCRIPTION_H
#define GAF_CONFIGURATION_SYSTEM_DESCRIPTION_H

#include <GAF/configuration/Configuration_report.h>
#include <GAF/core/Time.h>
#include <GAF/diagnostics/Event.h>
#include <GAF/properties/Property_definition.h>

#include <optional>
#include <string>
#include <vector>

namespace GAF
{

struct Property_declaration
{
    Property_definition definition{};
    Source_location where{};
};

// Kept as text until it is checked against the component's contract, which gives its type.
struct Parameter_setting
{
    std::string name{};
    std::string text{};
    std::string unit{"1"};
    Source_location where{};
};

struct Connection
{
    std::string port{};
    std::string property{};
    Duration max_age{};  // inputs only; zero disables the staleness check
    bool delayed{false}; // inputs only
    Source_location where{};
};

struct Order_constraint
{
    std::string after{}; // id of the component that must run first
    Source_location where{};
};

enum class Fault_policy : std::uint8_t
{
    shut_down_system,
    isolate_component
};

struct Component_description
{
    std::string id{};
    std::string type{};
    std::int32_t rate_hz{1};
    std::int32_t phase_ticks{0};
    Duration budget{}; // zero means no limit
    Fault_policy on_fault{Fault_policy::shut_down_system};
    std::vector<Parameter_setting> parameters{};
    std::vector<Connection> inputs{};
    std::vector<Connection> outputs{};
    std::vector<Order_constraint> order{};
    Source_location where{};
};

struct Channel_description
{
    std::string name{};
    Unit unit{};          // SI
    float64 minimum{0.0}; // SI
    float64 maximum{0.0}; // SI
};

// Metadata of a sensor or actuator. Actuators have no command path.
struct Device_description
{
    std::string id{};
    std::string type{};
    std::vector<Channel_description> channels{};
    Source_location where{};
};

struct Vehicle_description
{
    std::string id{};
    std::string type{};
    std::vector<Device_description> sensors{};
    std::vector<Device_description> actuators{};
    Source_location where{};
};

enum class Clock_mode : std::uint8_t
{
    simulated,
    wall_clock
};

struct Replay_description
{
    std::string id{};
    std::string file{};
    Source_location where{};
};

struct Simulation_description
{
    Clock_mode clock{Clock_mode::simulated};
    Duration duration{}; // zero means until stopped
    std::vector<Replay_description> replays{};
};

struct Recording_description
{
    std::string property{};
    std::int32_t rate_hz{1};
    Source_location where{};
};

struct Logging_description
{
    Severity minimum_severity{Severity::info};
    std::int32_t queue_capacity{1024};
    std::string output_directory{"log"};
    std::vector<Recording_description> recordings{};
};

struct Diagnostics_description
{
    std::int32_t event_queue_capacity{256};
    std::int32_t external_write_capacity{16};
    std::int32_t max_deadline_overruns{0}; // zero means never shut down because of overruns
};

struct Communication_channel_description
{
    std::string id{};
    std::string type{};
    std::int32_t capacity_bytes{0};
    Source_location where{};
};

// A file that the configuration or a replay came from.
struct Input_file
{
    std::string path{};
    std::int64_t bytes{0};
    std::int64_t checksum{0};
};

struct System_description
{
    std::string name{};
    std::int32_t base_rate_hz{1};
    std::vector<Property_declaration> properties{};
    std::vector<Component_description> components{};
    std::optional<Vehicle_description> vehicle{};
    Simulation_description simulation{};
    Logging_description logging{};
    Diagnostics_description diagnostics{};
    std::vector<Communication_channel_description> channels{};
    std::vector<Input_file> input_files{};
};

} // namespace GAF

#endif
