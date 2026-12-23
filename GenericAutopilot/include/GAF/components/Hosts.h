// Components that run a controller, a vehicle, or a sensor provider. Each registration function
// creates one instance to read its contract, so the new component type needs no hand-written
// descriptor. Inputs must be connected in configuration; outputs may be left unconnected.
#ifndef GAF_COMPONENTS_HOSTS_H
#define GAF_COMPONENTS_HOSTS_H

#include <GAF/components/Component_registry.h>
#include <GAF/hal/Sensor_provider.h>
#include <GAF/interfaces/Controller.h>
#include <GAF/interfaces/Vehicle_adapter.h>

namespace GAF
{

using Controller_factory = std::function<std::unique_ptr<Controller>()>;
using Vehicle_factory = std::function<std::unique_ptr<Vehicle_adapter>()>;
using Sensor_factory = std::function<std::unique_ptr<HAL::Sensor_provider>()>;

// These fail like Component_registry::add, and with invalid_argument if the factory returns null.
// Channel names must stay valid for as long as the registry holds the factory.
Status register_controller(Component_registry& registry, const std::string& type_name, Controller_factory factory);
Status register_vehicle(Component_registry& registry, const std::string& type_name, Vehicle_factory factory);
Status register_sensor(Component_registry& registry, const std::string& type_name, Sensor_factory factory);

} // namespace GAF

#endif
