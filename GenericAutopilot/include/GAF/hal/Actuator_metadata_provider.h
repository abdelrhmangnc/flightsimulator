// Describes actuators. There is deliberately no way to command one.
#ifndef GAF_HAL_ACTUATOR_METADATA_PROVIDER_H
#define GAF_HAL_ACTUATOR_METADATA_PROVIDER_H

#include <GAF/hal/Channel.h>

namespace GAF::HAL
{

class Actuator_metadata_provider
{
public:
    virtual ~Actuator_metadata_provider() = default;
    Actuator_metadata_provider(const Actuator_metadata_provider&) = delete;
    Actuator_metadata_provider& operator=(const Actuator_metadata_provider&) = delete;

    virtual Span<const Channel_descriptor> actuators() const noexcept = 0;

protected:
    Actuator_metadata_provider() = default;
};

} // namespace GAF::HAL

#endif
