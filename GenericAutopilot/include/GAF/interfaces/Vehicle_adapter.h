// The interface of a simulated vehicle: a mock, or a bridge to an external simulator.
#ifndef GAF_INTERFACES_VEHICLE_ADAPTER_H
#define GAF_INTERFACES_VEHICLE_ADAPTER_H

#include <GAF/hal/Channel.h>
#include <GAF/interfaces/Component_descriptor.h>
#include <GAF/interfaces/Parameter_set.h>

namespace GAF
{

class Vehicle_adapter
{
public:
    virtual ~Vehicle_adapter() = default;
    Vehicle_adapter(const Vehicle_adapter&) = delete;
    Vehicle_adapter& operator=(const Vehicle_adapter&) = delete;

    // ---- Contract: the same for every instance of a type. ----

    virtual Span<const Parameter_descriptor> parameters() const noexcept = 0;
    virtual Span<const HAL::Channel_descriptor> demands() const noexcept = 0;
    virtual Span<const HAL::Channel_descriptor> states() const noexcept = 0;

    // ---- Operation ----

    virtual Status configure(const Parameter_set& parameters) = 0;
    virtual Status reset() noexcept = 0;
    // Advances by one step. Demands follow the same rules as Controller::update() inputs. Every state
    // must be set, within its range. HAL::element_count() tells how channels are laid out in the lists. Must not
    // allocate or block.
    virtual Status
    step(Time_point now, Duration step, Span<const Sample<float64>> demands, Span<float64> states) noexcept = 0;

protected:
    Vehicle_adapter() = default;
};

} // namespace GAF

#endif
