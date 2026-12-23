// Airplanes simulated by JSBSim, an open-source flight dynamics library (decision D15).
#ifndef GAF_JSBSIM_JSBSIM_VEHICLE_H
#define GAF_JSBSIM_JSBSIM_VEHICLE_H

#include <GAF/components/Component_registry.h>

#include <functional>
#include <string>

namespace GAF::Jsbsim
{

// Receives JSBSim's warnings and errors, mostly while an aircraft is loaded.
using Message_sink = std::function<void(const std::string&)>;

// Adds type "jsbsim.airplane". The data directory contains JSBSim's "aircraft", "engine", and "systems"
// directories. Only use aircraft files that you trust: JSBSim lets them open files and network ports.
Status register_airplane(Component_registry& registry, const std::string& data_directory, Message_sink messages);

} // namespace GAF::Jsbsim

#endif
