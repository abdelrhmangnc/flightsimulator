// The component state machine.
#include <GAF/components/Component_state.h>

namespace GAF
{

bool is_allowed(const Component_state state, const Component_operation operation) noexcept
{
    bool allowed{false};
    switch (operation)
    {
    case Component_operation::configure:
        allowed = (state == Component_state::created);
        break;
    case Component_operation::initialize:
        allowed = (state == Component_state::configured);
        break;
    case Component_operation::enable:
        allowed = (state == Component_state::initialized);
        break;
    case Component_operation::execute:
    case Component_operation::disable:
        allowed = (state == Component_state::enabled);
        break;
    case Component_operation::reset:
        allowed = (state == Component_state::initialized) || (state == Component_state::faulted);
        break;
    case Component_operation::shut_down:
        allowed = (state != Component_state::shut_down);
        break;
    }
    return allowed;
}

Component_state next_state(const Component_state state, const Component_operation operation) noexcept
{
    Component_state next{state};
    switch (operation)
    {
    case Component_operation::configure:
        next = Component_state::configured;
        break;
    case Component_operation::initialize:
    case Component_operation::disable:
    case Component_operation::reset:
        next = Component_state::initialized;
        break;
    case Component_operation::enable:
        next = Component_state::enabled;
        break;
    case Component_operation::execute:
        break; // does not change the state
    case Component_operation::shut_down:
        next = Component_state::shut_down;
        break;
    }
    return next;
}

std::string_view to_text(const Component_state state) noexcept
{
    std::string_view text{"unknown"};
    switch (state)
    {
    case Component_state::created:
        text = "created";
        break;
    case Component_state::configured:
        text = "configured";
        break;
    case Component_state::initialized:
        text = "initialized";
        break;
    case Component_state::enabled:
        text = "enabled";
        break;
    case Component_state::faulted:
        text = "faulted";
        break;
    case Component_state::shut_down:
        text = "shut down";
        break;
    }
    return text;
}

} // namespace GAF
