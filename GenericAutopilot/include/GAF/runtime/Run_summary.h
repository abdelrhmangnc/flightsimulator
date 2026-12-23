// Text files written when a run ends.
#ifndef GAF_RUNTIME_RUN_SUMMARY_H
#define GAF_RUNTIME_RUN_SUMMARY_H

#include <GAF/diagnostics/Event_queue.h>
#include <GAF/hal/Output_directory.h>
#include <GAF/scheduler/Execution_engine.h>

namespace GAF
{

struct Run_summary
{
    std::int64_t ticks{0};
    Time_point end{};
    Duration slip{};
    std::int64_t dropped_log_records{0};
};

// Event counts and final component health. Identical for identical simulated runs.
std::string describe_run(const Run_summary& summary,
                         const Component_manager& components,
                         const Event_queue& events,
                         const Execution_engine& engine);

// Execution times as CSV. Different for every run.
std::string
describe_timing(const Run_summary& summary, const Component_manager& components, const Execution_engine& engine);

// Number of ticks that start before the duration ends.
std::int64_t ticks_within(Duration duration, std::int32_t base_rate_hz) noexcept;

Status write_file(HAL::Output_directory& directory, const std::string& name, std::string_view text);

} // namespace GAF

#endif
