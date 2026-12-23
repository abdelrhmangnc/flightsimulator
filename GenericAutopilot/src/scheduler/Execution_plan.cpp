// Plan construction.
#include <GAF/core/Assertion.h>
#include <GAF/scheduler/Execution_plan.h>

#include <utility>

namespace GAF
{

Result<Execution_plan> build_plan(const System_description& system, Configuration_report& report)
{
    Result<Execution_order> order{order_components(system, report)};
    if (!order.is_ok())
    {
        return Result<Execution_plan>{order.status().code()};
    }
    Execution_plan plan{};
    plan.base_rate_hz = system.base_rate_hz;
    plan.precedence = std::move(order.value().precedence);
    for (const std::size_t index : order.value().sequence)
    {
        const Component_description& component{system.components[index]};
        GAF_ASSERT((component.rate_hz > 0) && ((system.base_rate_hz % component.rate_hz) == 0));
        Plan_entry entry{};
        entry.component = index;
        entry.divider = system.base_rate_hz / component.rate_hz;
        entry.phase = component.phase_ticks;
        entry.step = tick_time(1, component.rate_hz) - Time_point{};
        entry.budget = component.budget;
        plan.entries.push_back(entry);
    }
    return Result<Execution_plan>{std::move(plan)};
}

} // namespace GAF
