// Time sources.
#ifndef GAF_HAL_TIME_SERVICE_H
#define GAF_HAL_TIME_SERVICE_H

#include <GAF/core/Status.h>
#include <GAF/core/Time.h>

namespace GAF::HAL
{

// Paces the main loop. A simulated implementation jumps to the requested time; a real one waits.
class Time_service
{
public:
    virtual ~Time_service() = default;
    Time_service(const Time_service&) = delete;
    Time_service& operator=(const Time_service&) = delete;

    // Never decreases. The zero point is arbitrary.
    virtual Time_point now() const noexcept = 0;
    // Returns at or after the given time, or immediately if it has passed.
    virtual Status wait_until(Time_point time) noexcept = 0;

protected:
    Time_service() = default;
};

// Measures execution cost. Kept apart from Time_service so that measurements cannot influence
// simulated results.
class Stopwatch
{
public:
    virtual ~Stopwatch() = default;
    Stopwatch(const Stopwatch&) = delete;
    Stopwatch& operator=(const Stopwatch&) = delete;

    // Never decreases. The zero point is arbitrary.
    virtual Duration elapsed() const noexcept = 0;

protected:
    Stopwatch() = default;
};

} // namespace GAF::HAL

#endif
