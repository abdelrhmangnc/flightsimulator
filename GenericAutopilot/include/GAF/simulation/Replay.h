// Plays recorded data back as if it came from sensors.
#ifndef GAF_SIMULATION_REPLAY_H
#define GAF_SIMULATION_REPLAY_H

#include <GAF/components/Component_registry.h>
#include <GAF/configuration/System_description.h>
#include <GAF/hal/File_system.h>
#include <GAF/hal/Sensor_provider.h>

#include <vector>

namespace GAF::Simulation
{

struct Recorded_channel
{
    std::string name{};
    Unit unit{};
    Property_type type{Property_type::real64};
    std::vector<Sample<float64>> samples{}; // in order of time; element_count(type) for each time
};

// Reads the format written by the property log (docs/logging.md). Only float64, vector3, and attitude
// rows are used. The
// channel for property "/rover/speed" is named "rover-speed". Problems are reported with their line.
Result<std::vector<Recorded_channel>>
parse_recording(std::string_view csv, const std::string& file, Configuration_report& report);

// Before the first sample a channel has no data. After the last one it keeps that sample, whose age
// then grows, so readers with a max-age see it become stale.
class Replay_sensor final : public HAL::Sensor_provider
{
public:
    explicit Replay_sensor(std::shared_ptr<const std::vector<Recorded_channel>> recording);
    Span<const HAL::Channel_descriptor> channels() const noexcept override;
    Status reset() noexcept override;
    Status poll(Time_point now, Span<Sample<float64>> samples) noexcept override;

private:
    std::shared_ptr<const std::vector<Recorded_channel>> recording_;
    std::vector<HAL::Channel_descriptor> descriptors_{};
    std::vector<std::size_t> next_{}; // per channel, the first row not yet due
};

// Registers type "replay.<id>" for each replay in the description, and adds its file to the list of
// input files. Files are relative to the directory, which ends in '/' unless it is empty. Every
// problem is added to the report.
Status register_replays(Component_registry& registry,
                        HAL::File_system& files,
                        const std::string& directory,
                        System_description& system,
                        Configuration_report& report);

} // namespace GAF::Simulation

#endif
