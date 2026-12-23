// Four deliberately different mock vehicles, with matching mock sensors and controllers. They exist
// to exercise the framework: the motion is simplified and does not represent any real vehicle.
#ifndef GAF_SIMULATION_MOCK_VEHICLES_H
#define GAF_SIMULATION_MOCK_VEHICLES_H

#include <GAF/components/Component_registry.h>
#include <GAF/hal/Channel.h>

namespace GAF::Simulation
{

// A mock controller with these inputs and demands. It is open loop: each demand follows a slow sine
// wave between fractions of its range, and goes to zero while any input is not valid.
// Refuses vector and attitude channels, as the mock sensor does.
Status register_mock_controller(Component_registry& registry,
                                const std::string& type_name,
                                Span<const HAL::Channel_descriptor> inputs,
                                Span<const HAL::Channel_descriptor> demands);

// A mock sensor that measures these channels. Inputs are the true values and outputs, with the same
// names, the measured ones. Errors are repeatable: they depend only on the seed.
Status register_mock_sensor(Component_registry& registry,
                            const std::string& type_name,
                            Span<const HAL::Channel_descriptor> channels);

// Registers "mock.rover", "mock.multirotor", "mock.boat", and "mock.helicopter", and for each a "-sensor" and a
// "-controller" type.
Status register_mock_vehicles(Component_registry& registry);

} // namespace GAF::Simulation

#endif
