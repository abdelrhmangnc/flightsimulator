#include <GAF/configuration/Configuration_snapshot.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/diagnostics/Event_queue.h>
#include <GAF/logging/Run_log.h>
#include <GAF/runtime/Run_summary.h>

#include <Allocation_counter.h>
#include <Memory_files.h>
#include <gtest/gtest.h>

using namespace GAF;

namespace
{

class Run_log_test : public testing::Test
{
protected:
    Run_log_test()
    {
        Property_definition number{};
        number.path = "/a/number";
        number.unit = Units::meter;
        EXPECT_TRUE(store.define(number).is_ok());
        Property_definition text{};
        text.path = "/a/text";
        text.type = Property_type::text;
        text.default_value = make_text("say \"hi\", ok").value();
        text.access = Access::constant;
        EXPECT_TRUE(store.define(text).is_ok());
        EXPECT_TRUE(store.seal().is_ok());
        output = store.claim_output<float64>("/a/number", Units::meter, Component_id{1U}).value();
    }
    Run_log make(const std::size_t capacity, const Severity severity = Severity::info)
    {
        return Run_log{store, Log_settings{{{store.find("/a/number").value(), 2}, {store.find("/a/text").value(), 4}},
                                           capacity,
                                           severity,
                                           {"mover"}}};
    }

    Event_queue events{8U};
    Property_store store{events, 1U};
    Output_port<float64> output{};
    Testing::Memory_directory directory{};
};

} // namespace

TEST_F(Run_log_test, WritesDuePropertiesExactly)
{
    Run_log log{make(8U)};
    ASSERT_TRUE(log.open(directory).is_ok());
    log.sample(0, Time_point::from_ns(0));
    ASSERT_TRUE(output.write(0.1, Time_point::from_ns(10)).is_ok());
    log.sample(1, Time_point::from_ns(10));
    log.sample(2, Time_point::from_ns(20));
    log.write_samples();
    EXPECT_EQ(directory.files["properties.csv"], "time-ns,property,type,unit,value,quality\n"
                                                 "0,/a/number,float64,m,0,never-written\n"
                                                 "0,/a/text,text,1,\"say \"\"hi\"\", ok\",valid\n"
                                                 "20,/a/number,float64,m,0.1,valid\n");
}

TEST_F(Run_log_test, OverflowIsCounted)
{
    Run_log log{make(1U)};
    ASSERT_TRUE(log.open(directory).is_ok());
    log.sample(0, {});
    EXPECT_EQ(log.dropped(), 1);
    log.write_samples();
    log.sample(2, {}); // only one property is due, so it fits
    EXPECT_EQ(log.dropped(), 1);
}

TEST_F(Run_log_test, SeparatesTimingEventsAndFiltersBySeverity)
{
    Run_log log{make(1U, Severity::warning)};
    ASSERT_TRUE(log.open(directory).is_ok());
    Event event{};
    EXPECT_TRUE(log.consume(event).is_ok()); // info: left out
    event.severity = Severity::error;
    event.code = Event_code::write_rejected;
    event.source = Component_id{1U};
    event.property = store.find("/a/number").value();
    event.detail = 7;
    event.value = 2.5;
    EXPECT_TRUE(log.consume(event).is_ok());
    event.code = Event_code::deadline_overrun;
    event.source = Component_id{9U};
    EXPECT_TRUE(log.consume(event).is_ok());
    const std::string header{"time-ns,severity,event,source,property,detail,value\n"};
    EXPECT_EQ(directory.files["events.csv"], header + "0,error,write rejected,mover,/a/number,7,2.5\n");
    EXPECT_EQ(directory.files["timing-events.csv"], header + "0,error,deadline overrun,unknown,,7,\n");
}

TEST_F(Run_log_test, KeepsTheFirstFailure)
{
    Run_log unopened{make(1U)};
    directory.fail_to_create = "events.csv";
    EXPECT_EQ(unopened.open(directory).code(), Status_code::io_error);

    directory.fail_to_create.clear();
    Run_log log{make(8U)};
    ASSERT_TRUE(log.open(directory).is_ok());
    directory.writes_until_failure = 1;
    log.sample(0, {});
    log.write_samples();
    EXPECT_EQ(log.status().code(), Status_code::io_error);
    directory.writes_until_failure = -1;
    const std::string before{directory.files["properties.csv"]};
    log.sample(2, {});
    log.write_samples();
    EXPECT_EQ(directory.files["properties.csv"], before); // no rows after a gap
    EXPECT_EQ(log.flush().code(), Status_code::io_error);
}

TEST_F(Run_log_test, DoesNotAllocateWhileRunning)
{
    Run_log log{make(8U)};
    directory.reserved_bytes = 100'000U;
    ASSERT_TRUE(log.open(directory).is_ok());
    const std::int64_t before{Testing::allocation_count()};
    for (std::int64_t tick{0}; tick < 100; ++tick)
    {
        log.sample(tick, Time_point::from_ns(tick));
        log.write_samples();
        static_cast<void>(log.consume(Event{}));
    }
    EXPECT_EQ(Testing::allocation_count(), before);
}

TEST(ValueText, RoundTrips)
{
    const Property_value values[]{true,
                                  std::int32_t{-5},
                                  std::uint32_t{4294967295U},
                                  std::int64_t{INT64_MIN},
                                  0.1,
                                  -1.7976931348623157e308,
                                  5e-324,
                                  Vector3_value{0.1, -1.7976931348623157e308, 5e-324},
                                  Attitude_value{-1.2345678901234567e-300, -0.6, -0.8, -1.2345678901234567e-300}};
    for (const Property_value& value : values)
    {
        Value_buffer buffer{};
        const std::string_view text{to_text(value, buffer)};
        const Result<Property_value> parsed{parse_value(type_of(value), text)};
        ASSERT_TRUE(parsed.is_ok()) << text;
        EXPECT_EQ(parsed.value(), value) << text;
    }
}

TEST(Checksum, MatchesAdler32)
{
    EXPECT_EQ(checksum(""), 1);
    EXPECT_EQ(checksum("Wikipedia"), 0x11E60398);                  // published example
    EXPECT_EQ(checksum(std::string(10'000U, '\xFF')), 0xB623EB2B); // zlib.adler32(b"\xff" * 10000)
}

TEST(TicksWithin, RoundsUp)
{
    const auto ticks = [](const std::int64_t ms, const std::int32_t rate)
    {
        return ticks_within(Duration::from_ns(ms * 1'000'000), rate);
    };
    EXPECT_EQ(ticks(0, 100), 0);
    EXPECT_EQ(ticks(1000, 100), 100); // ticks 0 to 99
    EXPECT_EQ(ticks(1001, 100), 101);
    EXPECT_EQ(ticks(10, 3), 1);
    EXPECT_EQ(ticks(2'147'483'647, 1'000'000), 2'147'483'647'000); // largest that can be configured
}
