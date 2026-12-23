// In-memory services.
#include <GAF/simulation/Mock_services.h>

#include <algorithm>

namespace GAF::Simulation
{

Loopback_channel::Loopback_channel(const std::size_t capacity) : ring_(capacity)
{
}

Status Loopback_channel::try_send(const Span<const char> bytes) noexcept
{
    if (bytes.size() > (ring_.size() - used_))
    {
        return Status{Status_code::capacity_exceeded};
    }
    for (const char byte : bytes)
    {
        ring_[(first_ + used_) % ring_.size()] = byte;
        ++used_;
    }
    return Status{};
}

Result<std::size_t> Loopback_channel::try_receive(const Span<char> buffer) noexcept
{
    const std::size_t count{std::min(buffer.size(), used_)};
    for (std::size_t i{0U}; i < count; ++i)
    {
        buffer[i] = ring_[first_];
        first_ = (first_ + 1U) % ring_.size();
        --used_;
    }
    return Result<std::size_t>{count};
}

HAL::Byte_channels create_channels(const std::vector<Communication_channel_description>& descriptions,
                                   Configuration_report& report)
{
    HAL::Byte_channels channels{};
    for (const Communication_channel_description& description : descriptions)
    {
        if ((description.type == "loopback") && (description.capacity_bytes > 0))
        {
            channels.emplace(description.id,
                             std::make_unique<Loopback_channel>(static_cast<std::size_t>(description.capacity_bytes)));
        }
        else
        {
            report.push_back({Status_code::not_found, description.where,
                              "communication channel '" + description.id + "' has unknown type '" + description.type +
                                  "' or no capacity"});
        }
    }
    return channels;
}

Result<std::string> Memory_store::load(const std::string& key)
{
    if (!HAL::is_valid_key(key))
    {
        return Result<std::string>{Status_code::invalid_argument};
    }
    const auto found = records_.find(key);
    return (found != records_.end()) ? Result<std::string>{found->second} : Result<std::string>{Status_code::not_found};
}

Status Memory_store::store(const std::string& key, const std::string_view data)
{
    if (!HAL::is_valid_key(key))
    {
        return Status{Status_code::invalid_argument};
    }
    records_.insert_or_assign(key, std::string{data});
    return Status{};
}

Described_actuators::Described_actuators(const Vehicle_description& vehicle)
{
    for (const Device_description& actuator : vehicle.actuators)
    {
        for (const Channel_description& channel : actuator.channels)
        {
            names_.push_back(actuator.id + "." + channel.name);
            channels_.push_back({{}, channel.unit, channel.minimum, channel.maximum});
        }
    }
    // Only now, because growing the list of names moves them.
    for (std::size_t i{0U}; i < names_.size(); ++i)
    {
        channels_[i].name = names_[i];
    }
}

Span<const HAL::Channel_descriptor> Described_actuators::actuators() const noexcept
{
    return Span<const HAL::Channel_descriptor>{channels_.data(), channels_.size()};
}

} // namespace GAF::Simulation
