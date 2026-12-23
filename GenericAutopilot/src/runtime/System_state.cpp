// The system state machine.
#include <GAF/runtime/System_state.h>

namespace GAF
{

bool is_valid_transition(const System_state from, const System_state to) noexcept
{
    bool valid{false};
    switch (to)
    {
    case System_state::created:
        break; // only the initial state
    case System_state::configured:
        valid = (from == System_state::created);
        break;
    case System_state::initialized:
        valid = (from == System_state::configured) || (from == System_state::paused);
        break;
    case System_state::running:
        valid = (from == System_state::initialized) || (from == System_state::paused);
        break;
    case System_state::paused:
        valid = (from == System_state::running);
        break;
    case System_state::faulted:
        valid = (from != System_state::faulted) && (from != System_state::shut_down);
        break;
    case System_state::shut_down:
        valid = (from != System_state::shut_down);
        break;
    }
    return valid;
}

std::string_view to_text(const System_state state) noexcept
{
    std::string_view text{"unknown"};
    switch (state)
    {
    case System_state::created:
        text = "created";
        break;
    case System_state::configured:
        text = "configured";
        break;
    case System_state::initialized:
        text = "initialized";
        break;
    case System_state::running:
        text = "running";
        break;
    case System_state::paused:
        text = "paused";
        break;
    case System_state::faulted:
        text = "faulted";
        break;
    case System_state::shut_down:
        text = "shut down";
        break;
    }
    return text;
}

} // namespace GAF
