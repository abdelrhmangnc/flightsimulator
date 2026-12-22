// Ring buffer of events.
#include <GAF/core/Assertion.h>
#include <GAF/diagnostics/Event_queue.h>

namespace GAF
{

Event_queue::Event_queue(const std::size_t capacity) : events_(capacity)
{
    GAF_ASSERT(capacity > 0U);
}

void Event_queue::record(const Event& event) noexcept
{
    const auto code = static_cast<std::size_t>(event.code);
    if (code < counts_.size())
    {
        ++counts_[code];
    }
    const auto severity = static_cast<std::size_t>(event.severity);
    if (severity < severity_counts_.size())
    {
        ++severity_counts_[severity];
    }
    const std::int64_t sequence{next_sequence_};
    ++next_sequence_;
    if (size_ == events_.size())
    {
        ++dropped_;
    }
    else
    {
        Event& slot{events_[(first_ + size_) % events_.size()]};
        slot = event;
        slot.sequence = sequence;
        ++size_;
    }
}

std::optional<Event> Event_queue::pop() noexcept
{
    std::optional<Event> event{};
    if (size_ > 0U)
    {
        event = events_[first_];
        first_ = (first_ + 1U) % events_.size();
        --size_;
    }
    return event;
}

std::size_t Event_queue::size() const noexcept
{
    return size_;
}

std::int64_t Event_queue::count(const Event_code code) const noexcept
{
    const auto index = static_cast<std::size_t>(code);
    return (index < counts_.size()) ? counts_[index] : 0;
}

std::int64_t Event_queue::count(const Severity severity) const noexcept
{
    const auto index = static_cast<std::size_t>(severity);
    return (index < severity_counts_.size()) ? severity_counts_[index] : 0;
}

std::int64_t Event_queue::dropped() const noexcept
{
    return dropped_;
}

} // namespace GAF
