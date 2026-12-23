// Key rules shared by all persistent stores.
#include <GAF/hal/Persistent_store.h>

#include <algorithm>

namespace GAF::HAL
{

bool is_valid_key(const std::string_view key) noexcept
{
    constexpr std::size_t longest_key{63U};
    const auto is_allowed = [](const char c)
    {
        return ((c >= 'a') && (c <= 'z')) || ((c >= '0') && (c <= '9')) || (c == '-');
    };
    return !key.empty() && (key.size() <= longest_key) && std::all_of(key.begin(), key.end(), is_allowed);
}

} // namespace GAF::HAL
