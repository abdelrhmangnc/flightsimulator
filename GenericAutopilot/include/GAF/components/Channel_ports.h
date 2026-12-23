// Connects lists of numeric channels to properties.
#ifndef GAF_COMPONENTS_CHANNEL_PORTS_H
#define GAF_COMPONENTS_CHANNEL_PORTS_H

#include <GAF/hal/Channel.h>
#include <GAF/interfaces/Port_binder.h>

#include <vector>

namespace GAF
{

// One port per channel, with the channel's name and unit.
std::vector<Port_descriptor> ports_for(Span<const HAL::Channel_descriptor> channels, bool required);

class Channel_inputs
{
public:
    // Startup only.
    Status bind(Span<const HAL::Channel_descriptor> channels, Port_binder& ports);
    // Reads every channel. A valid value outside the channel's range becomes invalid.
    Span<const Sample<float64>> read(Time_point now) noexcept;

private:
    std::vector<HAL::Channel_descriptor> channels_{};
    std::vector<Input_port<float64>> ports_{};
    std::vector<Sample<float64>> samples_{};
};

class Channel_outputs
{
public:
    // Startup only.
    Status bind(Span<const HAL::Channel_descriptor> channels, Port_binder& ports);
    // Buffer to fill before write(). Values start at zero.
    Span<Sample<float64>> samples() noexcept;
    // Writes valid samples with their own time, ignores never_written ones, and invalidates the
    // property for any other quality. A value outside the channel's range is not written: its
    // property becomes invalid, and out_of_range is returned after the other channels are written.
    Status write() noexcept;

private:
    std::vector<HAL::Channel_descriptor> channels_{};
    std::vector<Output_port<float64>> ports_{};
    std::vector<Sample<float64>> samples_{};
};

} // namespace GAF

#endif
