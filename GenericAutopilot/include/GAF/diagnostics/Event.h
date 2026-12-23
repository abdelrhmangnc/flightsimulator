// A diagnostic event: fixed size, so recording one never allocates.
#ifndef GAF_DIAGNOSTICS_EVENT_H
#define GAF_DIAGNOSTICS_EVENT_H

#include <GAF/core/Identifier.h>
#include <GAF/core/Time.h>
#include <GAF/core/Types.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace GAF
{

enum class Severity : std::uint8_t
{
    debug,
    info,
    warning,
    error,
    fatal
};

enum class Event_code : std::uint8_t
{
    state_changed,
    transition_rejected,
    component_fault,
    health_changed,
    component_isolated,
    deadline_overrun,
    tick_slip,
    input_became_stale,
    input_became_invalid,
    input_recovered,
    write_rejected,
    external_write_rejected,
    log_records_dropped,
    log_write_failed,
    shutdown_requested
};
constexpr std::size_t severity_count{static_cast<std::size_t>(Severity::fatal) + 1U};
constexpr std::size_t event_code_count{static_cast<std::size_t>(Event_code::shutdown_requested) + 1U};

struct Event
{
    std::int64_t sequence{0}; // assigned by the recorder; a gap means events were dropped
    Time_point time{};
    Event_code code{Event_code::state_changed};
    Severity severity{Severity::info};
    Component_id source{framework_id};
    Property_id property{};
    std::int64_t detail{0}; // meaning depends on code, for example a Status_code
    float64 value{0.0};     // offending value, where there is one
};
static_assert(std::is_trivially_copyable_v<Event>, "events must be cheap to queue");

std::string_view to_text(Severity severity) noexcept;
std::string_view to_text(Event_code code) noexcept;

} // namespace GAF

#endif
