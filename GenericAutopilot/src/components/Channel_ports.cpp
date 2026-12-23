// Channel to property connections.
#include <GAF/components/Channel_ports.h>

#include <array>
#include <type_traits>

namespace GAF
{
namespace
{

// Also false for NaN.
template <typename T>
bool is_in_range(const HAL::Channel_descriptor& channel, const T& value) noexcept
{
    return check_value(Property_value{value}, channel.minimum, channel.maximum).is_ok();
}

// Copies between a value and its places in the list of samples.
std::array<float64, 1> elements_of(const float64 value) noexcept
{
    return {{value}};
}
template <typename T>
auto elements_of(const T& value) noexcept
{
    return elements(value);
}
void assemble(const Sample<float64>* const samples, float64& value) noexcept
{
    value = samples[0U].value;
}
void assemble(const Sample<float64>* const samples, Vector3_value& value) noexcept
{
    value = {samples[0U].value, samples[1U].value, samples[2U].value};
}
void assemble(const Sample<float64>* const samples, Attitude_value& value) noexcept
{
    value = {samples[0U].value, samples[1U].value, samples[2U].value, samples[3U].value};
}

// One sample for a whole channel. It is valid only if every element is, and as old as the oldest.
template <typename T>
Sample<T> join(const Sample<float64>* const samples, const std::size_t count) noexcept
{
    Sample<T> result{T{}, samples[0U].time, samples[0U].quality};
    assemble(samples, result.value);
    for (std::size_t i{1U}; i < count; ++i)
    {
        if (samples[i].quality != result.quality)
        {
            result.quality = Quality::invalid;
        }
        if (samples[i].time.ns() < result.time.ns())
        {
            result.time = samples[i].time;
        }
    }
    return result;
}

template <typename T>
Status write_one(const HAL::Channel_descriptor& channel, Output_port<T>& port, const Sample<T>& sample) noexcept
{
    Status status{};
    if (sample.quality == Quality::valid)
    {
        if (!is_in_range(channel, sample.value))
        {
            port.invalidate();
            status = Status{Status_code::out_of_range};
        }
        else if (port.is_connected())
        {
            status = port.write(sample.value, sample.time);
        }
        else
        {
            // An output that nobody asked for in configuration.
        }
    }
    else if (sample.quality != Quality::never_written)
    {
        port.invalidate();
    }
    else
    {
        // No data yet, so the property keeps its state.
    }
    return status;
}

// Creates a port of each channel's type and binds it.
template <template <typename> class Port, typename Any_port>
Status bind_all(const std::vector<HAL::Channel_descriptor>& channels, std::vector<Any_port>& ports, Port_binder& binder)
{
    Status result{};
    for (const HAL::Channel_descriptor& channel : channels)
    {
        Any_port port{Port<float64>{}};
        Status status{};
        if (channel.type == Property_type::vector3)
        {
            port = Port<Vector3_value>{};
        }
        else if (channel.type == Property_type::attitude)
        {
            port = Port<Attitude_value>{};
        }
        else if (channel.type != Property_type::real64)
        {
            status = Status{Status_code::invalid_argument}; // no other type is made of float64
        }
        else
        {
            // Already the right type.
        }
        if (status.is_ok())
        {
            status = std::visit([&binder, &channel](auto& typed) { return binder.bind(channel.name, typed); }, port);
        }
        ports.push_back(port);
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
        ports.push_back({channel.name, channel.type, channel.unit, required, channel.frame});
    }
    return ports;
}

Status Channel_inputs::bind(const Span<const HAL::Channel_descriptor> channels, Port_binder& ports)
{
    channels_.assign(channels.begin(), channels.end());
    samples_.resize(HAL::element_count(channels));
    return bind_all<Input_port>(channels_, ports_, ports);
}

Span<const Sample<float64>> Channel_inputs::read(const Time_point now) noexcept
{
    std::size_t next{0U};
    for (std::size_t i{0U}; i < ports_.size(); ++i)
    {
        const HAL::Channel_descriptor& channel{channels_[i]};
        std::visit(
            [this, &channel, &next, now](const auto& port)
            {
                const auto sample = port.read(now);
                const bool is_usable{(sample.quality != Quality::valid) || is_in_range(channel, sample.value)};
                for (const float64 element : elements_of(sample.value))
                {
                    samples_[next] =
                        Sample<float64>{element, sample.time, is_usable ? sample.quality : Quality::invalid};
                    ++next;
                }
            },
            ports_[i]);
    }
    return Span<const Sample<float64>>{samples_.data(), samples_.size()};
}

Status Channel_outputs::bind(const Span<const HAL::Channel_descriptor> channels, Port_binder& ports)
{
    channels_.assign(channels.begin(), channels.end());
    samples_.resize(HAL::element_count(channels));
    return bind_all<Output_port>(channels_, ports_, ports);
}

Span<Sample<float64>> Channel_outputs::samples() noexcept
{
    return Span<Sample<float64>>{samples_.data(), samples_.size()};
}

Status Channel_outputs::write() noexcept
{
    Status result{};
    std::size_t next{0U};
    for (std::size_t i{0U}; i < ports_.size(); ++i)
    {
        const HAL::Channel_descriptor& channel{channels_[i]};
        const std::size_t count{element_count(channel.type)};
        const Sample<float64>* const samples{&samples_[next]};
        const Status status{std::visit(
            [&channel, samples, count](auto& port)
            {
                using T = typename std::decay_t<decltype(port)>::Value;
                return write_one(channel, port, join<T>(samples, count));
            },
            ports_[i])};
        result = result.is_ok() ? status : result;
        next += count;
    }
    return result;
}

} // namespace GAF
