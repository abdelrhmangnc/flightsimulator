// In-memory stand-ins for hardware services.
#ifndef GAF_SIMULATION_MOCK_SERVICES_H
#define GAF_SIMULATION_MOCK_SERVICES_H

#include <GAF/configuration/System_description.h>
#include <GAF/hal/Actuator_metadata_provider.h>
#include <GAF/hal/Byte_channel.h>
#include <GAF/hal/Persistent_store.h>

#include <map>
#include <vector>

namespace GAF::Simulation
{

// Returns the bytes that were sent, in order.
class Loopback_channel final : public HAL::Byte_channel
{
public:
    explicit Loopback_channel(std::size_t capacity);
    Status try_send(Span<const char> bytes) noexcept override;
    Result<std::size_t> try_receive(Span<char> buffer) noexcept override;

private:
    std::vector<char> ring_;
    std::size_t first_{0U};
    std::size_t used_{0U};
};

// Creates the channels in the configuration. The only type is "loopback"; any other is reported and
// left out.
HAL::Byte_channels create_channels(const std::vector<Communication_channel_description>& descriptions,
                                   Configuration_report& report);

class Memory_store final : public HAL::Persistent_store
{
public:
    Result<std::string> load(const std::string& key) override;
    Status store(const std::string& key, std::string_view data) override;

private:
    std::map<std::string, std::string> records_{};
};

// Presents the actuators of a vehicle description, which must outlive it. Channel names are
// "<actuator>.<channel>".
class Described_actuators final : public HAL::Actuator_metadata_provider
{
public:
    explicit Described_actuators(const Vehicle_description& vehicle);
    Span<const HAL::Channel_descriptor> actuators() const noexcept override;

private:
    std::vector<std::string> names_{};
    std::vector<HAL::Channel_descriptor> channels_{};
};

} // namespace GAF::Simulation

#endif
