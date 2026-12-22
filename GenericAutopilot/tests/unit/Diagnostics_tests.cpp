#include <GAF/core/Assertion.h>
#include <GAF/diagnostics/Event_queue.h>

#include <Allocation_counter.h>
#include <gtest/gtest.h>

#include <set>

using namespace GAF;

namespace
{
Event make_event(const Event_code code, const std::int64_t detail)
{
    Event event{};
    event.code = code;
    event.detail = detail;
    return event;
}
} // namespace

TEST(EventQueue, ReturnsEventsInOrderAcrossWraparound)
{
    Event_queue queue{3U};
    std::int64_t expected{0};
    for (std::int64_t i{0}; i < 10; ++i)
    {
        queue.record(make_event(Event_code::state_changed, i));
        if (i % 2 == 1)
        {
            for (int n{0}; n < 2; ++n)
            {
                const std::optional<Event> event{queue.pop()};
                ASSERT_TRUE(event.has_value());
                EXPECT_EQ(event->detail, expected);
                EXPECT_EQ(event->sequence, expected);
                ++expected;
            }
        }
    }
    EXPECT_FALSE(queue.pop().has_value());
    EXPECT_EQ(queue.dropped(), 0);
}

TEST(EventQueue, OverflowKeepsEarliestAndStaysVisible)
{
    Event_queue queue{2U};
    for (std::int64_t i{0}; i < 5; ++i)
    {
        queue.record(make_event(Event_code::write_rejected, i));
    }
    EXPECT_EQ(queue.size(), 2U);
    EXPECT_EQ(queue.dropped(), 3);
    EXPECT_EQ(queue.count(Event_code::write_rejected), 5); // exact despite the drops
    EXPECT_EQ(queue.pop()->detail, 0);
    EXPECT_EQ(queue.pop()->detail, 1);
    queue.record(make_event(Event_code::write_rejected, 5));
    EXPECT_EQ(queue.pop()->sequence, 5); // the gap from 1 to 5 shows that events are missing
}

TEST(EventQueue, DoesNotAllocateAfterConstruction)
{
    Event_queue queue{4U};
    const std::int64_t before{Testing::allocation_count()};
    for (int i{0}; i < 100; ++i)
    {
        queue.record(Event{});
        static_cast<void>(queue.pop());
        queue.record(Event{});
    }
    EXPECT_EQ(Testing::allocation_count(), before);
}

TEST(EventQueueDeathTest, ZeroCapacityIsAProgrammingError)
{
    if (!assertions_enabled())
    {
        GTEST_SKIP() << "assertions are disabled in this build";
    }
    EXPECT_DEATH(Event_queue{0U}, "assertion failed");
}

TEST(EventText, EveryValueIsDistinctAndNonEmpty)
{
    std::set<std::string_view> texts{};
    for (std::size_t i{0U}; i < event_code_count; ++i)
    {
        texts.insert(to_text(static_cast<Event_code>(i)));
    }
    EXPECT_EQ(texts.size(), event_code_count);
    EXPECT_EQ(texts.count(""), 0U);
    EXPECT_EQ(to_text(Severity::fatal), "fatal");
}
