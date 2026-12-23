// Sequential execution of a plan.
#include <GAF/scheduler/Execution_engine.h>

#include <algorithm>
#include <utility>

namespace GAF
{

Execution_engine::Execution_engine(Execution_plan plan,
                                   Component_manager& components,
                                   HAL::Stopwatch& stopwatch,
                                   Event_recorder& events)
    : plan_{std::move(plan)}, components_{components}, stopwatch_{stopwatch}, events_{events},
      statistics_(components.size())
{
}

Status Execution_engine::execute_tick(const std::int64_t tick, const Time_point now) noexcept
{
    for (const Plan_entry& entry : plan_.entries)
    {
        if (is_due(entry, tick) && (components_.state(entry.component) == Component_state::enabled))
        {
            const Duration before{stopwatch_.elapsed()};
            const Status status{components_.execute(entry.component, Execution_context{tick, now, entry.step})};
            measure(entry, Duration::from_ns(stopwatch_.elapsed().ns() - before.ns()), now);
            if (!status.is_ok())
            {
                const bool fatal{handle_fault(entry.component, now)};
                if (fatal)
                {
                    return status;
                }
            }
        }
    }
    return Status{};
}

void Execution_engine::measure(const Plan_entry& entry, const Duration elapsed, const Time_point now) noexcept
{
    Execution_statistics& statistics{statistics_[entry.component]};
    ++statistics.executions;
    statistics.last = elapsed;
    statistics.longest = Duration::from_ns(std::max(statistics.longest.ns(), elapsed.ns()));
    statistics.total = Duration::from_ns(statistics.total.ns() + elapsed.ns());
    if ((entry.budget.ns() > 0) && (elapsed.ns() > entry.budget.ns()))
    {
        ++statistics.overruns;
        ++overruns_;
        Event event{};
        event.time = now;
        event.code = Event_code::deadline_overrun;
        event.severity = Severity::warning;
        event.source = component_id_for(entry.component);
        event.detail = elapsed.ns();
        events_.record(event);
    }
}

bool Execution_engine::handle_fault(const std::size_t component, const Time_point now) noexcept
{
    const bool isolate{components_.fault_policy(component) == Fault_policy::isolate_component};
    Event event{};
    event.time = now;
    event.code = isolate ? Event_code::component_isolated : Event_code::shutdown_requested;
    event.severity = isolate ? Severity::warning : Severity::fatal;
    event.source = component_id_for(component);
    events_.record(event);
    return !isolate;
}

const Execution_plan& Execution_engine::plan() const noexcept
{
    return plan_;
}

const std::vector<Execution_statistics>& Execution_engine::statistics() const noexcept
{
    return statistics_;
}

std::int64_t Execution_engine::overruns() const noexcept
{
    return overruns_;
}

void Execution_engine::reset_statistics() noexcept
{
    std::fill(statistics_.begin(), statistics_.end(), Execution_statistics{});
    overruns_ = 0;
}

} // namespace GAF
