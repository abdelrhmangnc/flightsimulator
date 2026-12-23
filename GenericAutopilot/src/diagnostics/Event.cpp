// Text for severities and event codes.
#include <GAF/diagnostics/Event.h>

#include <array>

namespace GAF
{
namespace
{

// In enumerator order.
constexpr std::array<std::string_view, severity_count> severity_texts{{"debug", "info", "warning", "error", "fatal"}};
constexpr std::array<std::string_view, event_code_count> code_texts{
    {"state changed", "transition rejected", "component fault", "health changed", "component isolated",
     "deadline overrun", "tick slip", "input became stale", "input became invalid", "input recovered", "write rejected",
     "external write rejected", "log records dropped", "log write failed", "shutdown requested"}};
static_assert(!code_texts.back().empty(), "every event code needs a text");

template <std::size_t N>
std::string_view look_up(const std::array<std::string_view, N>& texts, const std::size_t index) noexcept
{
    return (index < N) ? texts[index] : std::string_view{"unknown"};
}

} // namespace

std::string_view to_text(const Severity severity) noexcept
{
    return look_up(severity_texts, static_cast<std::size_t>(severity));
}

std::string_view to_text(const Event_code code) noexcept
{
    return look_up(code_texts, static_cast<std::size_t>(code));
}

} // namespace GAF
