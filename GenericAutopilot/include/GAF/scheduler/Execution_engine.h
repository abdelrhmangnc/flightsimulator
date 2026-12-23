// Runs the components that are due in a tick, one after another, and measures them.
#ifndef GAF_SCHEDULER_EXECUTION_ENGINE_H
#define GAF_SCHEDULER_EXECUTION_ENGINE_H

#include <GAF/components/Component_manager.h>
#include <GAF/hal/Time_service.h>
#include <GAF/scheduler/Execution_plan.h>

namespace GAF
{

struct Execution_statistics
{
    std::int64_t executions{0};
    std::int64_t overruns{0};
    Duration last{};
    Duration longest{};
    Duration total{};
};

class Execution_engine
{
public:
    // The references must outlive the engine.
    Execution_engine(Execution_plan plan,
                     Component_manager& components,
                     HAL::Stopwatch& stopwatch,
                     Event_recorder& events);

    // Runs every enabled component that is due. A component over its budget is reported after it
    // returns; a single thread cannot interrupt it. If a component faults and its policy is to
    // isolate it, the tick continues. Otherwise the tick stops and component_fault is returned.
    Status execute_tick(std::int64_t tick, Time_point now) noexcept;

    const Execution_plan& plan() const noexcept;
    // One entry per component, by component index.
    const std::vector<Execution_statistics>& statistics() const noexcept;
    // Total over all components.
    std::int64_t overruns() const noexcept;
    void reset_statistics() noexcept;

private:
    void measure(const Plan_entry& entry, Duration elapsed, Time_point now) noexcept;
    // Records what the fault policy decided. Returns true if the system must stop.
    bool handle_fault(std::size_t component, Time_point now) noexcept;

    Execution_plan plan_;
    Component_manager& components_;
    HAL::Stopwatch& stopwatch_;
    Event_recorder& events_;
    std::vector<Execution_statistics> statistics_;
    std::int64_t overruns_{0};
};

} // namespace GAF

#endif
