// Small components that show how to write one. None is related to flight.
#ifndef GAF_DEMO_DEMO_COMPONENTS_H
#define GAF_DEMO_DEMO_COMPONENTS_H

#include <GAF/components/Component_registry.h>
#include <GAF/hal/Byte_channel.h>

namespace GAF::Demo
{

// demo.signal-generator  a sine or square wave
// demo.low-pass          smooths a signal
// demo.counter           counts its own executions
// demo.fault-injector    passes a signal through until it misbehaves on purpose
// demo.sender            sends a number over a byte channel
// demo.receiver          receives it
// demo.turntable         attitude of a platform that turns at a constant rate
// demo.body-to-ned       converts a vector from body to north-east-down coordinates
// The channels must outlive every component created from the registry.
Status register_demo_components(Component_registry& registry, HAL::Byte_channels& channels);

} // namespace GAF::Demo

#endif
