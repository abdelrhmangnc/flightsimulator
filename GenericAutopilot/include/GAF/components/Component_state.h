// Component lifecycle states and the operations allowed in each.
#ifndef GAF_COMPONENTS_COMPONENT_STATE_H
#define GAF_COMPONENTS_COMPONENT_STATE_H

#include <cstdint>
#include <string_view>

namespace GAF
{

enum class Component_state : std::uint8_t
{
    created,
    configured,
    initialized, // ready, but not executing
    enabled,     // executing
    faulted,
    shut_down
};

enum class Component_operation : std::uint8_t
{
    configure,
    initialize,
    enable,
    execute,
    disable,
    reset,
    shut_down
};

bool is_allowed(Component_state state, Component_operation operation) noexcept;

// State after the operation succeeds. Precondition: the operation is allowed in the given state.
Component_state next_state(Component_state state, Component_operation operation) noexcept;

std::string_view to_text(Component_state state) noexcept;

} // namespace GAF

#endif
