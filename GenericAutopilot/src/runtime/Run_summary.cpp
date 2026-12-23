// End-of-run reports.
#include <GAF/logging/Run_log.h>
#include <GAF/runtime/Run_summary.h>

namespace GAF
{
namespace
{

std::string_view to_text(const Health health) noexcept
{
    std::string_view text{"unknown"};
    switch (health)
    {
    case Health::healthy:
        text = "healthy";
        break;
    case Health::degraded:
        text = "degraded";
        break;
    case Health::failed:
        text = "failed";
        break;
    }
    return text;
}

} // namespace

std::string describe_run(const Run_summary& summary,
                         const Component_manager& components,
                         const Event_queue& events,
                         const Execution_engine& engine)
{
    std::string text{"ticks completed: "};
    text.append(std::to_string(summary.ticks)).append("\nend time (ns): ").append(std::to_string(summary.end.ns()));
    text.append("\nlog records dropped: ").append(std::to_string(summary.dropped_log_records));
    text.append("\nevents dropped: ").append(std::to_string(events.dropped()));
    text.append("\n\nevents (timing events are in timing.csv):\n");
    for (std::size_t i{0U}; i < event_code_count; ++i)
    {
        const auto code = static_cast<Event_code>(i);
        if (!is_timing_event(code) && (events.count(code) > 0))
        {
            text.append("  ").append(GAF::to_text(code)).append(": ").append(std::to_string(events.count(code)));
            text.append("\n");
        }
    }
    text.append("\ncomponents:\n");
    for (const Plan_entry& entry : engine.plan().entries)
    {
        const Component_report report{components.report(entry.component)};
        text.append("  ").append(components.name(entry.component)).append(": executed ");
        text.append(std::to_string(engine.statistics()[entry.component].executions)).append(" times, last health ");
        text.append(to_text(report.health)).append(", detail ").append(std::to_string(report.detail_code));
        text.append("\n");
    }
    return text;
}

std::string
describe_timing(const Run_summary& summary, const Component_manager& components, const Execution_engine& engine)
{
    std::string text{"component,executions,overruns,budget-ns,longest-ns,mean-ns\n"};
    for (const Plan_entry& entry : engine.plan().entries)
    {
        const Execution_statistics& statistics{engine.statistics()[entry.component]};
        const std::int64_t mean{(statistics.executions > 0) ? (statistics.total.ns() / statistics.executions) : 0};
        text.append(components.name(entry.component));
        for (const std::int64_t value :
             {statistics.executions, statistics.overruns, entry.budget.ns(), statistics.longest.ns(), mean})
        {
            text.append(",").append(std::to_string(value));
        }
        text.append("\n");
    }
    // How far the schedule was shifted by late ticks.
    text.append("(schedule slip),,,,").append(std::to_string(summary.slip.ns())).append(",\n");
    return text;
}

std::int64_t ticks_within(const Duration duration, const std::int32_t base_rate_hz) noexcept
{
    // Durations come from configuration as at most 2^31 ms, so this cannot overflow at the highest
    // allowed rate when whole seconds are split off first.
    constexpr std::int64_t ns_per_s{1'000'000'000};
    const std::int64_t rate{base_rate_hz};
    const std::int64_t remainder{(duration.ns() % ns_per_s) * rate};
    const std::int64_t rounded_up{(remainder + ns_per_s - 1) / ns_per_s};
    return ((duration.ns() / ns_per_s) * rate) + rounded_up;
}

Status write_file(HAL::Output_directory& directory, const std::string& name, const std::string_view text)
{
    const Result<std::unique_ptr<HAL::Output_file>> file{directory.create(name)};
    if (!file.is_ok())
    {
        return file.status();
    }
    const Status written{file.value()->write(text)};
    return written.is_ok() ? file.value()->flush() : written;
}

} // namespace GAF
