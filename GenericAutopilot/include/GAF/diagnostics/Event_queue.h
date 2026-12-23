// Bounded event queue with exact per-code counters.
#ifndef GAF_DIAGNOSTICS_EVENT_QUEUE_H
#define GAF_DIAGNOSTICS_EVENT_QUEUE_H

#include <GAF/diagnostics/Event_recorder.h>

#include <array>
#include <optional>
#include <vector>

namespace GAF
{

class Event_queue final : public Event_recorder
{
public:
    // Allocates all storage. Precondition: capacity > 0.
    explicit Event_queue(std::size_t capacity);

    // When full, the new event is dropped, because the earliest events usually show the cause.
    // Dropped events are still counted and still use a sequence number.
    void record(const Event& event) noexcept override;

    // Oldest event first, or nothing if the queue is empty.
    std::optional<Event> pop() noexcept;

    std::size_t size() const noexcept;
    // Number of events recorded with this code, including dropped ones.
    std::int64_t count(Event_code code) const noexcept;
    std::int64_t count(Severity severity) const noexcept;
    std::int64_t dropped() const noexcept;

private:
    std::vector<Event> events_;
    std::size_t first_{0U};
    std::size_t size_{0U};
    std::int64_t next_sequence_{0};
    std::int64_t dropped_{0};
    std::array<std::int64_t, event_code_count> counts_{};
    std::array<std::int64_t, severity_count> severity_counts_{};
};

} // namespace GAF

#endif
