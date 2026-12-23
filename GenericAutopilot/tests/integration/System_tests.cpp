// Whole systems running on fake clocks.
#include <GAF/runtime/System.h>

#include <Allocation_counter.h>
#include <Fakes.h>
#include <Memory_files.h>
#include <gtest/gtest.h>

#include <algorithm>

using namespace GAF;
using Testing::add_probe;
using Testing::Probe_script;

namespace
{

class System_test : public testing::Test
{
protected:
    System_test()
    {
        script.time = &time;
        script.stopwatch = &stopwatch;
        description.base_rate_hz = 1000;
        system.add_sink(sink);
    }
    Status configure()
    {
        return system.configure(description, registry, report);
    }
    void start()
    {
        ASSERT_TRUE(configure().is_ok()) << to_text(report.at(0U));
        ASSERT_TRUE(system.initialize().is_ok());
        ASSERT_TRUE(system.start().is_ok());
        script.calls.clear();
    }
    Sample<Property_value> read(const std::string& path)
    {
        const Property_store& store{*system.properties()};
        return store.sample(store.find(path).value()).value();
    }
    float64 real(const std::string& path)
    {
        return std::get<float64>(read(path).value);
    }

    System_description description{};
    Probe_script script{};
    Component_registry registry{Testing::make_probe_registry(script)};
    Configuration_report report{};
    Testing::Fake_time time{};
    Testing::Fake_stopwatch stopwatch{};
    Testing::Collecting_sink sink{};
    System system{Services{time, stopwatch}};
};

using Calls = std::vector<std::string>;

} // namespace

TEST_F(System_test, RunsRatesAndPhasesInDataFlowOrder)
{
    add_probe(description, "slow", "fast", 250).phase_ticks = 1; // declared first, runs after its source
    add_probe(description, "fast", "", 500);
    start();
    ASSERT_TRUE(system.run(6).is_ok());
    EXPECT_EQ(script.calls, (Calls{"fast@0", "slow@1", "fast@2", "fast@4", "slow@5"}));
    EXPECT_EQ(system.tick(), 6);
    EXPECT_EQ(time.now_ns, 5'000'000); // the start of tick 5
}

TEST_F(System_test, ConsumerSeesTheSameTickUnlessDelayed)
{
    add_probe(description, "a", "", 1000); // writes 1, 2, 3, ...
    add_probe(description, "same", "a", 1000);
    add_probe(description, "late", "a", 1000).inputs[0].delayed = true;
    start();
    ASSERT_TRUE(system.run(5).is_ok());
    EXPECT_DOUBLE_EQ(real("/a"), 5.0);
    EXPECT_DOUBLE_EQ(real("/same"), 6.0); // 5 + 1
    EXPECT_DOUBLE_EQ(real("/late"), 5.0); // 4 + 1
}

TEST_F(System_test, PublishesFrameworkProperties)
{
    add_probe(description, "a", "", 1000);
    start();
    ASSERT_TRUE(system.run(251).is_ok());
    EXPECT_DOUBLE_EQ(real("/simulation/time"), 0.25);
    EXPECT_EQ(std::get<std::int64_t>(read("/simulation/tick").value), 250);
    EXPECT_EQ(std::get<std::uint32_t>(read("/simulation/status").value),
              static_cast<std::uint32_t>(System_state::running));
}

TEST_F(System_test, ComponentsMayReadButNotRedefineFrameworkProperties)
{
    Property_declaration clash{};
    clash.definition.path = "/simulation/tick";
    description.properties.push_back(clash);
    add_probe(description, "a", "", 1000).outputs[0].property = "/simulation/time";
    EXPECT_FALSE(configure().is_ok());
    std::string text{};
    for (const Configuration_issue& issue : report)
    {
        text += issue.message + "\n";
    }
    EXPECT_NE(text.find("'/simulation/tick' is already defined"), std::string::npos) << text;
    EXPECT_NE(text.find("written by the framework"), std::string::npos) << text;
    EXPECT_EQ(system.state(), System_state::faulted);
}

TEST_F(System_test, RejectsOperationsInTheWrongState)
{
    EXPECT_EQ(system.initialize().code(), Status_code::invalid_state);
    EXPECT_EQ(system.start().code(), Status_code::invalid_state);
    EXPECT_EQ(system.step().code(), Status_code::invalid_state);
    EXPECT_EQ(system.run(0).code(), Status_code::invalid_state);
    EXPECT_EQ(system.pause().code(), Status_code::invalid_state);
    EXPECT_EQ(system.reset().code(), Status_code::invalid_state);
    EXPECT_EQ(system.enable_component("a").code(), Status_code::invalid_state);
    add_probe(description, "a", "", 1000);
    ASSERT_TRUE(configure().is_ok());
    EXPECT_EQ(configure().code(), Status_code::invalid_state);
    EXPECT_EQ(system.state(), System_state::configured);
    EXPECT_EQ(system.events()->count(Event_code::transition_rejected), 1);
}

TEST_F(System_test, InitializationFailureShutsDownInReverseOrder)
{
    add_probe(description, "a", "", 1000);
    add_probe(description, "b", "a", 1000).on_fault = Fault_policy::isolate_component; // not enough to continue
    add_probe(description, "c", "b", 1000);
    ASSERT_TRUE(configure().is_ok());
    script.calls.clear();
    script.fail_call = "b.initialize";
    EXPECT_EQ(system.initialize().code(), Status_code::component_fault);
    EXPECT_EQ(script.calls, (Calls{"a.initialize", "b.initialize", "c.shutdown", "b.shutdown", "a.shutdown"}));
    EXPECT_EQ(system.state(), System_state::faulted);
    EXPECT_EQ(sink.count(Event_code::component_fault), 1);
    EXPECT_EQ(system.start().code(), Status_code::invalid_state);
}

// Injects a failure into every lifecycle call. Whatever fails, the system must notice, and every
// component that was configured must be shut down exactly once.
TEST(SystemFaults, EveryLifecycleFailureIsNoticedAndCleanedUp)
{
    for (const char* const operation : {"configure", "initialize", "enable", "execute", "disable", "reset"})
    {
        for (const char* const victim : {"a", "b", "c"})
        {
            Probe_script script{};
            script.fail_call = std::string{victim} + "." + operation;
            script.fail_at = 2;
            const Component_registry registry{Testing::make_probe_registry(script)};
            Testing::Fake_time time{};
            Testing::Fake_stopwatch stopwatch{};
            Testing::Collecting_sink sink{};
            Configuration_report report{};
            System_description description{};
            add_probe(description, "a", "", 1);
            add_probe(description, "b", "a", 1);
            add_probe(description, "c", "b", 1);
            {
                System system{Services{time, stopwatch}};
                system.add_sink(sink);
                static_cast<void>(system.configure(description, registry, report));
                static_cast<void>(system.initialize());
                static_cast<void>(system.start());
                static_cast<void>(system.run(4));
                static_cast<void>(system.pause());
                static_cast<void>(system.reset());
            }
            EXPECT_EQ(sink.count(Event_code::component_fault), 1) << script.fail_call;
            for (const char* const name : {"a", "b", "c"})
            {
                const std::string shutdown{std::string{name} + ".shutdown"};
                EXPECT_EQ(std::count(script.calls.begin(), script.calls.end(), shutdown), 1)
                    << shutdown << " after " << script.fail_call;
            }
            EXPECT_EQ(sink.events.back().code, Event_code::state_changed);
            EXPECT_EQ(sink.events.back().detail, static_cast<std::int64_t>(System_state::shut_down));
        }
    }
}

TEST_F(System_test, IsolatedFaultLeavesTheRestRunning)
{
    add_probe(description, "a", "", 1000).on_fault = Fault_policy::isolate_component;
    add_probe(description, "b", "a", 1000);
    script.fail_call = "a.execute";
    script.fail_at = 2;
    start();
    ASSERT_TRUE(system.run(4).is_ok());
    EXPECT_EQ(script.calls, (Calls{"a@0", "b@0", "a@1", "b@1", "a@2", "b@2", "b@3"}));
    EXPECT_EQ(read("/a").quality, Quality::invalid);
    EXPECT_EQ(read("/b").quality, Quality::valid);
    EXPECT_EQ(sink.count(Event_code::component_isolated), 1);
    EXPECT_EQ(sink.count(Event_code::input_became_invalid), 1);
    EXPECT_EQ(std::get<std::int64_t>(read("/diagnostics/error-count").value), 1);
}

TEST_F(System_test, FatalFaultStopsTheTickAndShutsDown)
{
    add_probe(description, "a", "", 1000);
    add_probe(description, "b", "a", 1000);
    script.fail_call = "a.execute";
    script.fail_at = 1;
    start();
    EXPECT_EQ(system.run(10).code(), Status_code::component_fault);
    EXPECT_EQ(script.calls, (Calls{"a@0", "b@0", "a@1", "b.disable", "b.shutdown", "a.shutdown"}));
    EXPECT_EQ(system.state(), System_state::faulted);
    EXPECT_EQ(sink.count(Event_code::shutdown_requested), 1);
}

TEST_F(System_test, OverrunsAreMeasuredAndReported)
{
    add_probe(description, "a", "", 1000).budget = Duration::from_ns(100);
    script.cost_ns["a"] = 100; // exactly the budget is allowed
    start();
    ASSERT_TRUE(system.run(3).is_ok());
    EXPECT_EQ(sink.count(Event_code::deadline_overrun), 0);
    script.cost_ns["a"] = 101;
    ASSERT_TRUE(system.run(2).is_ok());
    EXPECT_EQ(sink.count(Event_code::deadline_overrun), 2);
    const Execution_statistics& statistics{system.engine()->statistics().at(0U)};
    EXPECT_EQ(statistics.executions, 5);
    EXPECT_EQ(statistics.overruns, 2);
    EXPECT_EQ(statistics.longest.ns(), 101);
    EXPECT_EQ(statistics.total.ns(), 502);
}

TEST_F(System_test, OverrunLimitShutsDown)
{
    description.diagnostics.max_deadline_overruns = 3;
    add_probe(description, "a", "", 1000).budget = Duration::from_ns(1);
    script.cost_ns["a"] = 2;
    start();
    EXPECT_EQ(system.run(10).code(), Status_code::capacity_exceeded);
    EXPECT_EQ(system.engine()->overruns(), 3);
    EXPECT_EQ(system.state(), System_state::faulted);
}

TEST_F(System_test, LateTicksSlipWithoutSkipping)
{
    description.simulation.clock = Clock_mode::wall_clock;
    add_probe(description, "a", "", 1000);
    time.now_ns = 7'000; // the service's zero point is arbitrary
    start();
    ASSERT_TRUE(system.run(2).is_ok());
    EXPECT_EQ(system.slip().ns(), 0);
    script.cost_ns["a"] = 1'400'000;
    ASSERT_TRUE(system.step().is_ok()); // tick 2 takes 1.4 ms of its 1 ms
    script.cost_ns["a"] = 0;
    ASSERT_TRUE(system.run(2).is_ok());
    EXPECT_EQ(system.slip().ns(), 400'000); // counted once, not again on tick 4
    EXPECT_EQ(sink.count(Event_code::tick_slip), 1);
    EXPECT_EQ(time.now_ns, 7'000 + 4'000'000 + 400'000);
    EXPECT_EQ(script.calls, (Calls{"a@0", "a@1", "a@2", "a@3", "a@4"}));
}

TEST_F(System_test, SimulatedClockNeverSlips)
{
    add_probe(description, "a", "", 1000);
    script.cost_ns["a"] = 5'000'000;
    start();
    ASSERT_TRUE(system.run(5).is_ok());
    EXPECT_EQ(sink.count(Event_code::tick_slip), 0);
}

TEST_F(System_test, PauseDoesNotCountAsLateness)
{
    description.simulation.clock = Clock_mode::wall_clock;
    add_probe(description, "a", "", 1000);
    start();
    ASSERT_TRUE(system.run(3).is_ok());
    ASSERT_TRUE(system.pause().is_ok());
    EXPECT_EQ(system.step().code(), Status_code::invalid_state);
    time.now_ns += 1'000'000'000;
    ASSERT_TRUE(system.start().is_ok());
    time.now_ns += 50; // a little time always passes before the next step
    ASSERT_TRUE(system.run(2).is_ok());
    EXPECT_EQ(system.slip().ns(), 0);
    EXPECT_EQ(script.calls, (Calls{"a@0", "a@1", "a@2", "a@3", "a@4"}));
}

TEST_F(System_test, ClockFailureIsFatal)
{
    add_probe(description, "a", "", 1000);
    start();
    time.fail = true;
    EXPECT_EQ(system.step().code(), Status_code::io_error);
    EXPECT_EQ(system.state(), System_state::faulted);
}

TEST_F(System_test, ResetRepeatsTheRunExactly)
{
    add_probe(description, "a", "", 1000).on_fault = Fault_policy::isolate_component;
    add_probe(description, "b", "a", 500);
    add_probe(description, "c", "b", 1000).inputs[0].delayed = true;
    script.fail_call = "a.execute";
    script.fail_at = 5; // the isolated component must come back too
    start();
    const auto record = [this]
    {
        std::vector<Property_value> values{};
        for (int i{0}; i < 10; ++i)
        {
            EXPECT_TRUE(system.step().is_ok());
            for (const char* const path : {"/a", "/b", "/c", "/simulation/time"})
            {
                values.push_back(read(path).value);
                values.emplace_back(static_cast<std::int32_t>(read(path).quality));
            }
        }
        return values;
    };
    const std::vector<Property_value> first{record()};
    ASSERT_TRUE(system.pause().is_ok());
    ASSERT_TRUE(system.reset().is_ok());
    EXPECT_EQ(system.tick(), 0);
    ASSERT_TRUE(system.start().is_ok());
    EXPECT_EQ(record(), first);
}

TEST_F(System_test, ComponentsCanBeSwitchedOffAndOn)
{
    add_probe(description, "a", "", 1000);
    start();
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_TRUE(system.disable_component("a").is_ok());
    EXPECT_EQ(system.disable_component("a").code(), Status_code::invalid_state);
    EXPECT_EQ(system.disable_component("none").code(), Status_code::not_found);
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(read("/a").quality, Quality::invalid);
    EXPECT_TRUE(system.enable_component("a").is_ok());
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(read("/a").quality, Quality::valid);
    EXPECT_EQ(script.calls, (Calls{"a@0", "a.disable", "a.enable", "a@2"}));
}

TEST_F(System_test, SinkFailuresAreCounted)
{
    add_probe(description, "a", "", 1000);
    sink.fail = true;
    start();
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_GT(system.failed_sink_writes(), 0);
}

TEST_F(System_test, DoesNotAllocateWhileRunning)
{
    add_probe(description, "a", "", 1000).budget = Duration::from_ns(1);
    add_probe(description, "b", "a", 500).inputs[0].max_age = Duration::from_ns(1);
    add_probe(description, "c", "b", 1000).inputs[0].delayed = true;
    script.record_execution = false; // the recording itself would allocate
    script.fail_call = "";
    // Short names keep the probes' own strings within the small-string buffer.
    System quiet{Services{time, stopwatch}};
    ASSERT_TRUE(quiet.configure(description, registry, report).is_ok());
    ASSERT_TRUE(quiet.initialize().is_ok());
    ASSERT_TRUE(quiet.start().is_ok());
    const std::int64_t before{Testing::allocation_count()};
    script.cost_ns.clear();
    ASSERT_TRUE(quiet.run(10'000).is_ok());
    EXPECT_EQ(Testing::allocation_count(), before);
    EXPECT_EQ(quiet.engine()->statistics().at(0U).executions, 10'000);
}

TEST_F(System_test, LoggingDoesNotAllocateOrAffectResults)
{
    add_probe(description, "a", "", 1000);
    add_probe(description, "b", "a", 500).inputs[0].delayed = true;
    description.logging.recordings = {{"/a", 1000, {}}, {"/b", 100, {}}};
    script.record_execution = false;
    Testing::Memory_directory files{};
    files.reserved_bytes = 1'000'000U;
    System logged{Services{time, stopwatch, &files}};
    ASSERT_TRUE(logged.configure(description, registry, report).is_ok());
    ASSERT_TRUE(logged.initialize().is_ok());
    ASSERT_TRUE(logged.start().is_ok());
    const std::int64_t before{Testing::allocation_count()};
    ASSERT_TRUE(logged.run(1'000).is_ok());
    EXPECT_EQ(Testing::allocation_count(), before);
    logged.shut_down();
    EXPECT_TRUE(logged.log_status().is_ok());
    const std::string& csv{files.files["properties.csv"]};
    EXPECT_EQ(std::count(csv.begin(), csv.end(), '\n'), 1 + 1'000 + 100);
    EXPECT_NE(files.files["report.txt"].find("ticks completed: 1000"), std::string::npos);
    EXPECT_NE(files.files["timing.csv"].find("a,1000,0,0,"), std::string::npos);
}

TEST_F(System_test, LogProblemsAreEventsAndDoNotStopTheRun)
{
    add_probe(description, "a", "", 1000);
    add_probe(description, "b", "", 1000);
    description.logging.recordings = {{"/a", 1000, {}}, {"/b", 1000, {}}};
    description.logging.queue_capacity = 1;
    Testing::Memory_directory files{};
    System logged{Services{time, stopwatch, &files}};
    logged.add_sink(sink);
    ASSERT_TRUE(logged.configure(description, registry, report).is_ok());
    ASSERT_TRUE(logged.initialize().is_ok());
    ASSERT_TRUE(logged.start().is_ok());
    ASSERT_TRUE(logged.run(3).is_ok());
    EXPECT_EQ(sink.count(Event_code::log_records_dropped), 3);
    files.writes_until_failure = 0;
    EXPECT_TRUE(logged.run(3).is_ok());
    EXPECT_EQ(sink.count(Event_code::log_write_failed), 1); // once, not on every tick
    EXPECT_EQ(logged.log_status().code(), Status_code::io_error);
}

TEST_F(System_test, FailureToWriteTheReportIsVisible)
{
    add_probe(description, "a", "", 1000);
    Testing::Memory_directory files{};
    System logged{Services{time, stopwatch, &files}};
    ASSERT_TRUE(logged.configure(description, registry, report).is_ok());
    files.fail_to_create = "report.txt";
    logged.shut_down();
    EXPECT_EQ(logged.log_status().code(), Status_code::io_error);
}

TEST_F(System_test, ReportAndSnapshotNameHealthAndAccess)
{
    add_probe(description, "a", "", 1000);
    add_probe(description, "b", "", 1000).on_fault = Fault_policy::isolate_component;
    for (const auto& [path, access] :
         {std::pair{"/fixed", Access::constant}, std::pair{"/outside", Access::external_write}})
    {
        Property_declaration property{};
        property.definition.path = path;
        property.definition.access = access;
        description.properties.push_back(property);
    }
    script.reports["a"] = {Health::degraded, 7};
    script.reports["b"] = {Health::failed, 8};
    Testing::Memory_directory files{};
    System logged{Services{time, stopwatch, &files}};
    ASSERT_TRUE(logged.configure(description, registry, report).is_ok());
    ASSERT_TRUE(logged.initialize().is_ok());
    ASSERT_TRUE(logged.start().is_ok());
    ASSERT_TRUE(logged.run(2).is_ok());
    logged.shut_down();
    const std::string& written{files.files["report.txt"]};
    EXPECT_NE(written.find("a: executed 2 times, last health degraded, detail 7"), std::string::npos) << written;
    EXPECT_NE(written.find("b: executed 1 times, last health failed, detail 8"), std::string::npos) << written;
    const std::string& snapshot{files.files["configuration.txt"]};
    EXPECT_NE(snapshot.find("/fixed float64 1 written-by constant"), std::string::npos) << snapshot;
    EXPECT_NE(snapshot.find("/outside float64 1 written-by external"), std::string::npos) << snapshot;
}
