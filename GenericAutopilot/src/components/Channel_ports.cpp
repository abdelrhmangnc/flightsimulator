// Channel to property connections.
#include <GAF/components/Channel_ports.h>

#include <string>

namespace GAF
{
namespace
{

// Also false for NaN.
bool is_in_range(const HAL::Channel_descriptor& channel, const float64 value) noexcept
{
    return (value >= channel.minimum) && (value <= channel.maximum);
}

template <typename Port>
Status bind_all(const std::vector<HAL::Channel_descriptor>& channels, std::vector<Port>& ports, Port_binder& binder)
{
    Status result{};
    for (std::size_t i{0U}; i < channels.size(); ++i)
    {
        const Status status{binder.bind(channels[i].name, ports[i])};
        result = result.is_ok() ? status : result;
    }
    return result;
}

} // namespace

std::vector<Port_descriptor> ports_for(const Span<const HAL::Channel_descriptor> channels, const bool required)
{
    std::vector<Port_descriptor> ports{};
    for (const HAL::Channel_descriptor& channel : channels)
    {
        ports.push_back({channel.name, Property_type::real64, channel.unit, required});
    }
    return ports;
}

Status Channel_inputs::bind(const Span<const HAL::Channel_descriptor> channels, Port_binder& ports)
{
    channels_.assign(channels.begin(), channels.end());
    ports_.resize(channels.size());
    samples_.resize(channels.size());
    return bind_all(channels_, ports_, ports);
}

Span<const Sample<float64>> Channel_inputs::read(const Time_point now) noexcept
{
    for (std::size_t i{0U}; i < ports_.size(); ++i)
    {
        samples_[i] = ports_[i].read(now);
        if ((samples_[i].quality == Quality::valid) && !is_in_range(channels_[i], samples_[i].value))
        {
            samples_[i].quality = Quality::invalid;
        }
    }
    return Span<const Sample<float64>>{samples_.data(), samples_.size()};
}

Status Channel_outputs::bind(const Span<const HAL::Channel_descriptor> channels, Port_binder& ports)
{
    channels_.assign(channels.begin(), channels.end());
    ports_.resize(channels.size());
    samples_.resize(channels.size());
    return bind_all(channels_, ports_, ports);
}

Span<Sample<float64>> Channel_outputs::samples() noexcept
{
    return Span<Sample<float64>>{samples_.data(), samples_.size()};
}

Status Channel_outputs::write() noexcept
{
    Status result{};
    for (std::size_t i{0U}; i < ports_.size(); ++i)
    {
        const Sample<float64>& sample{samples_[i]};
        if (sample.quality == Quality::valid)
        {
            Status status{};
            if (!is_in_range(channels_[i], sample.value))
            {
                ports_[i].invalidate();
                status = Status{Status_code::out_of_range};
            }
            else if (ports_[i].is_connected())
            {
                status = ports_[i].write(sample.value, sample.time);
            }
            else
            {
                // An output that nobody asked for in configuration.
            }
            result = result.is_ok() ? status : result;
        }
        else if (sample.quality != Quality::never_written)
        {
            ports_[i].invalidate();
        }
        else
        {
            // No data yet, so the property keeps its state.
        }
    }
    return result;
}

} // namespace GAF
