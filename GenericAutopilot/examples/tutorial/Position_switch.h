// Tutorial component: turns on when a position passes a limit.
#ifndef GAF_EXAMPLES_TUTORIAL_POSITION_SWITCH_H
#define GAF_EXAMPLES_TUTORIAL_POSITION_SWITCH_H

#include <GAF/components/Component_registry.h>

namespace GAF::Tutorial
{

Status register_position_switch(Component_registry& registry);

} // namespace GAF::Tutorial

#endif
