// The interface every component implements.
#ifndef GAF_INTERFACES_COMPONENT_H
#define GAF_INTERFACES_COMPONENT_H

#include <GAF/interfaces/Parameter_set.h>
#include <GAF/interfaces/Port_binder.h>

#include <cstdint>

namespace GAF
{

struct Execution_context
{
    std::int64_t tick{0};
    Time_point now{};
    Duration step{}; // time between executions of this component
};

enum class Health : std::uint8_t
{
    healthy,
    degraded, // still working, with reduced quality
    failed    // treated like an error returned from execute()
};

struct Component_report
{
    Health health{Health::healthy};
    std::int32_t detail_code{0}; // meaning is defined by the component; recorded with the event
};

// The framework calls these in a valid order only, so an implementation need not check its own state.
// Any error puts the component in the faulted state and applies its on-fault policy.
class Component
{
public:
    virtual ~Component() = default;
    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    // ---- Startup: these may allocate. ----

    // Stores parameters and binds every port in the descriptor.
    virtual Status configure(const Parameter_set& parameters, Port_binder& ports) = 0;
    // Acquires resources. Called once.
    virtual Status initialize() = 0;

    // ---- Run time: these must not allocate or block. ----

    // Returns to the state after initialize(). Also called to recover from a fault.
    virtual Status reset() noexcept = 0;
    virtual Status enable() noexcept = 0;
    virtual Status execute(const Execution_context& context) noexcept = 0;
    virtual Status disable() noexcept = 0;
    // Checked after every execute().
    virtual Component_report report() const noexcept = 0;

    // Releases resources. Called exactly once if configure() was called, even after a fault.
    virtual void shutdown() noexcept = 0;

protected:
    Component() = default;
};

} // namespace GAF

#endif
