// Connects lists of channels to properties. HAL::element_count() describes the layout of the samples.
#ifndef GAF_COMPONENTS_CHANNEL_PORTS_H
#define GAF_COMPONENTS_CHANNEL_PORTS_H

#include <GAF/hal/Channel.h>
#include <GAF/interfaces/Port_binder.h>

#include <variant>
#include <vector>

namespace GAF
{

// One port per channel, with the channel's name, type, and unit.
std::vector<Port_descriptor> ports_for(Span<const HAL::Channel_descriptor> channels, bool required);

class Channel_inputs
{
public:
    // Startup only. Fails with invalid_argument if a channel is not a float64, vector, or attitude.
    Status bind(Span<const HAL::Channel_descriptor> channels, Port_binder& ports);
    // Reads every channel. A valid value outside the channel's range becomes invalid.
    Span<const Sample<float64>> read(Time_point now) noexcept;

private:
    using Any_port = std::variant<Input_port<float64>, Input_port<Vector3_value>, Input_port<Attitude_value>>;
    std::vector<HAL::Channel_descriptor> channels_{};
    std::vector<Any_port> ports_{};
    std::vector<Sample<float64>> samples_{};
};

class Channel_outputs
{
public:
    // Startup only. Fails with invalid_argument if a channel is not a float64, vector, or attitude.
    Status bind(Span<const HAL::Channel_descriptor> channels, Port_binder& ports);
    // Buffer to fill before write(). Values start at zero.
    Span<Sample<float64>> samples() noexcept;
    // A vector or attitude is valid if all its elements are, and has the time of its oldest element.
    // Writes valid samples with their own time, ignores never_written ones, and invalidates the
    // property for any other quality. A value outside the channel's range is not written: its
    // property becomes invalid, and out_of_range is returned after the other channels are written.
    Status write() noexcept;

private:
    using Any_port = std::variant<Output_port<float64>, Output_port<Vector3_value>, Output_port<Attitude_value>>;
    std::vector<HAL::Channel_descriptor> channels_{};
    std::vector<Any_port> ports_{};
    std::vector<Sample<float64>> samples_{};
};

} // namespace GAF

#endif
