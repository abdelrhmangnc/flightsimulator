// Records selected properties and all events of a run as CSV files.
#ifndef GAF_LOGGING_RUN_LOG_H
#define GAF_LOGGING_RUN_LOG_H

#include <GAF/hal/Diagnostic_sink.h>
#include <GAF/hal/Output_directory.h>
#include <GAF/properties/Property_store.h>

#include <string>
#include <vector>

namespace GAF
{

struct Recording
{
    Property_id property{};
    std::int32_t divider{1}; // recorded when tick % divider == 0
};

struct Log_settings
{
    std::vector<Recording> recordings{};
    std::size_t queue_capacity{1U}; // property values per tick
    Severity minimum_severity{Severity::info};
    std::vector<std::string> component_names{}; // Component_id 1 is the first; 0 is the framework
};

// Files: "properties.csv", "events.csv", and "timing-events.csv". The last holds the events that depend
// on the speed of the computer, so that the other two are identical for identical simulated runs.
// After the first failed write nothing more is written, and status() reports the failure.
class Run_log final : public HAL::Diagnostic_sink
{
public:
    // The store must outlive the log.
    Run_log(const Property_store& store, Log_settings settings);

    // Creates the files. Startup only.
    Status open(HAL::Output_directory& directory);

    // ---- Run time: these never allocate. ----

    // Copies the properties that are due into the queue. Those that do not fit are dropped and counted.
    void sample(std::int64_t tick, Time_point now) noexcept;
    // Writes the queue to the file. May block on the storage device.
    void write_samples() noexcept;
    // Writes one event, unless it is below the minimum severity.
    Status consume(const Event& event) noexcept override;
    Status flush() noexcept;

    std::int64_t dropped() const noexcept;
    Status status() const noexcept;

private:
    struct Sampled
    {
        std::size_t recording{0U};
        Time_point time{};
        Property_value value{};
        Quality quality{Quality::never_written};
    };
    using File = std::unique_ptr<HAL::Output_file>;

    void write(HAL::Output_file& file, std::string_view text) noexcept;
    void write_value(HAL::Output_file& file, const Property_value& value) noexcept;
    std::string_view component_name(Component_id id) const noexcept;

    const Property_store& store_;
    Log_settings settings_;
    std::vector<std::string> labels_{}; // per recording: ",<path>,<type>,<unit>,"
    std::vector<Sampled> queue_;
    std::size_t queued_{0U};
    std::int64_t dropped_{0};
    File properties_{};
    File events_{};
    File timing_events_{};
    Status status_{};
};

// True for events whose occurrence depends on the speed of the computer.
bool is_timing_event(Event_code code) noexcept;

} // namespace GAF

#endif
