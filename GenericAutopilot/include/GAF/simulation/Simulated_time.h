// Time that jumps instead of passing, so a simulated run is as fast as the computer allows.
#ifndef GAF_SIMULATION_SIMULATED_TIME_H
#define GAF_SIMULATION_SIMULATED_TIME_H

#include <GAF/hal/Time_service.h>

namespace GAF::Simulation
{

class Simulated_time final : public HAL::Time_service
{
public:
    Time_point now() const noexcept override
    {
        return now_;
    }
    Status wait_until(const Time_point time) noexcept override
    {
        now_ = (time.ns() > now_.ns()) ? time : now_;
        return Status{};
    }

private:
    Time_point now_{};
};

} // namespace GAF::Simulation

#endif
