// Two teaching controllers that close a loop around the mock vehicles (decision D19).
// They are for simulation only. They must not be used to operate a real vehicle: they know nothing of its
// limits, do not detect a wrong measurement, and were never analyzed or tested for such use.
#ifndef GAF_SIMULATION_HOLD_CONTROLLERS_H
#define GAF_SIMULATION_HOLD_CONTROLLERS_H

#include <GAF/components/Component_registry.h>

namespace GAF::Simulation
{

// "simulation.height-hold"   demands a climb rate that brings the height to its target
// "simulation.heading-hold"  demands a turn rate that brings the heading to its target, the shorter way round
// Each demand is the remaining error divided by the parameter "time-constant", limited to the range of the
// demand. It is zero while the measurement or the target is not valid.
Status register_hold_controllers(Component_registry& registry);

} // namespace GAF::Simulation

#endif
