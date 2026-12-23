// Source of sensor data.
#ifndef GAF_HAL_SENSOR_PROVIDER_H
#define GAF_HAL_SENSOR_PROVIDER_H

#include <GAF/hal/Channel.h>

namespace GAF::HAL
{

class Sensor_provider
{
public:
    virtual ~Sensor_provider() = default;
    Sensor_provider(const Sensor_provider&) = delete;
    Sensor_provider& operator=(const Sensor_provider&) = delete;

    virtual Span<const Channel_descriptor> channels() const noexcept = 0;
    // Starts again from the beginning.
    virtual Status reset() noexcept = 0;
    // Fills one sample per channel, or per element of a vector or attitude, with the latest data. The time of a sample
    // is when it was acquired, not when it was polled. A channel without data yet has quality never_written.
    virtual Status poll(Time_point now, Span<Sample<float64>> samples) noexcept = 0;

protected:
    Sensor_provider() = default;
};

} // namespace GAF::HAL

#endif
