// System lifecycle states and valid transitions.
#ifndef GAF_RUNTIME_SYSTEM_STATE_H
#define GAF_RUNTIME_SYSTEM_STATE_H

#include <cstdint>
#include <string_view>

namespace GAF
{

enum class System_state : std::uint8_t
{
    created,
    configured,
    initialized,
    running,
    paused,
    faulted,
    shut_down
};

bool is_valid_transition(System_state from, System_state to) noexcept;
std::string_view to_text(System_state state) noexcept;

} // namespace GAF

#endif
