// What runs, when, and in which order.
#ifndef GAF_SCHEDULER_EXECUTION_PLAN_H
#define GAF_SCHEDULER_EXECUTION_PLAN_H

#include <GAF/configuration/Configuration_validator.h>

namespace GAF
{

struct Plan_entry
{
    std::size_t component{0U}; // index in System_description::components
    std::int32_t divider{1};   // runs when tick % divider == phase
    std::int32_t phase{0};
    Duration step{};   // time between executions
    Duration budget{}; // zero means no limit
};

constexpr bool is_due(const Plan_entry& entry, const std::int64_t tick) noexcept
{
    return (tick % entry.divider) == entry.phase;
}

// Immutable once built. A different execution backend would be another consumer of this plan.
struct Execution_plan
{
    std::int32_t base_rate_hz{1};
    std::vector<Plan_entry> entries{}; // in execution order
    // Component indexes: first must run before second. The sequential engine does not need this
    // because entries are already ordered; a parallel one would.
    std::vector<std::pair<std::size_t, std::size_t>> precedence{};
};

// Precondition: the description has passed validate(). Fails if there is a dependency cycle.
Result<Execution_plan> build_plan(const System_description& system, Configuration_report& report);

} // namespace GAF

#endif
