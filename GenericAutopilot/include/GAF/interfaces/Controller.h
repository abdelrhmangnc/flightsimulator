// The interface of a controller. It sees named numbers only: no properties, scheduler, or hardware.
#ifndef GAF_INTERFACES_CONTROLLER_H
#define GAF_INTERFACES_CONTROLLER_H

#include <GAF/hal/Channel.h>
#include <GAF/interfaces/Component_descriptor.h>
#include <GAF/interfaces/Parameter_set.h>

namespace GAF
{

class Controller
{
public:
    virtual ~Controller() = default;
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    // ---- Contract: the same for every instance of a type. ----

    virtual Span<const Parameter_descriptor> parameters() const noexcept = 0;
    virtual Span<const HAL::Channel_descriptor> inputs() const noexcept = 0;
    // Abstract demands, such as a speed. Never actuator commands.
    virtual Span<const HAL::Channel_descriptor> demands() const noexcept = 0;

    // ---- Operation ----

    virtual Status configure(const Parameter_set& parameters) = 0;
    virtual Status reset() noexcept = 0;
    // Inputs are in the order of inputs(). One that is missing, stale, or outside its range does not
    // have quality valid. Every demand must be set, within its range. Must not allocate or block.
    virtual Status
    update(Time_point now, Duration step, Span<const Sample<float64>> inputs, Span<float64> demands) noexcept = 0;

protected:
    Controller() = default;
};

} // namespace GAF

#endif
