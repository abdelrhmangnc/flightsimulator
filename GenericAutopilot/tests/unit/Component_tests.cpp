#include <GAF/components/Component_manager.h>
#include <GAF/configuration/Configuration_validator.h>
#include <GAF/diagnostics/Event_queue.h>
#include <GAF/runtime/System_state.h>

#include <Fakes.h>
#include <gtest/gtest.h>

#include <set>

using namespace GAF;
using Testing::Probe_script;
using State = Component_state;
using Operation = Component_operation;

TEST(ComponentState, EveryTransition)
{
    // Rows are operations, columns are states, in enumerator order. Dash means not allowed.
    // States: created, configured, initialized, enabled, faulted, shut_down.
    const std::string table[]{
        "1-----", // configure
        "-2----", // initialize
        "--3---", // enable
        "---3--", // execute
        "---2--", // disable
        "--2-2-", // reset
        "55555-", // shut_down
    };
    for (std::size_t operation{0U}; operation < std::size(table); ++operation)
    {
        for (std::size_t state{0U}; state < 6U; ++state)
        {
            const char expected{table[operation][state]};
            const auto from = static_cast<State>(state);
            const auto action = static_cast<Operation>(operation);
            EXPECT_EQ(is_allowed(from, action), expected != '-') << operation << " in " << to_text(from);
            if (expected != '-')
            {
                EXPECT_EQ(static_cast<int>(next_state(from, action)), expected - '0') << operation;
            }
        }
    }
}

TEST(StateText, EveryValueIsDistinct)
{
    std::set<std::string_view> texts{};
    for (std::size_t i{0U}; i < 6U; ++i)
    {
        texts.insert(to_text(static_cast<State>(i)));
    }
    EXPECT_EQ(texts.size(), 6U);
    texts.clear();
    for (std::size_t i{0U}; i < 7U; ++i)
    {
        texts.insert(to_text(static_cast<System_state>(i)));
    }
    EXPECT_EQ(texts.size(), 7U);
    EXPECT_EQ(texts.count("unknown"), 0U);
}

TEST(SystemState, EveryTransition)
{
    // Rows are from, columns are to: created, configured, initialized, running, paused, faulted, shut_down.
    const std::string table[]{
        "-x---xx", // created
        "--x--xx", // configured
        "---x-xx", // initialized
        "----xxx", // running
        "--xx-xx", // paused
        "------x", // faulted
        "-------", // shut_down
    };
    for (std::size_t from{0U}; from < 7U; ++from)
    {
        for (std::size_t to{0U}; to < 7U; ++to)
        {
            EXPECT_EQ(is_valid_transition(static_cast<System_state>(from), static_cast<System_state>(to)),
                      table[from][to] == 'x')
                << from << " to " << to;
        }
    }
}

TEST(ComponentRegistry, CreatesKnownTypesOnly)
{
    Probe_script script{};
    Component_registry registry{Testing::make_probe_registry(script)};
    EXPECT_NE(registry.create("test.probe"), nullptr);
    EXPECT_EQ(registry.create("test.none"), nullptr);
    EXPECT_EQ(registry.add({"test.empty", {}, {}, {}}, {}).code(), Status_code::invalid_argument);
    EXPECT_EQ(registry.catalog().find("test.empty"), nullptr);
    EXPECT_EQ(registry.add(Testing::probe_type, [] { return nullptr; }).code(), Status_code::already_exists);
}

namespace
{

class Component_manager_test : public testing::Test
{
protected:
    Status configure()
    {
        for (const Property_definition& definition : framework_properties(system))
        {
            EXPECT_TRUE(store.define(definition).is_ok());
        }
        for (const Property_declaration& declaration : system.properties)
        {
            EXPECT_TRUE(store.define(declaration.definition).is_ok());
        }
        EXPECT_TRUE(store.seal().is_ok());
        return manager.configure(system, Testing::make_probe_registry(script), report);
    }
    void bring_up()
    {
        ASSERT_TRUE(configure().is_ok()) << to_text(report.at(0U));
        for (std::size_t i{0U}; i < manager.size(); ++i)
        {
            ASSERT_TRUE(manager.initialize(i, {}).is_ok());
            ASSERT_TRUE(manager.enable(i, {}).is_ok());
        }
    }
    Sample<Property_value> read(const std::string& path)
    {
        return store.sample(store.find(path).value()).value();
    }
    static Execution_context at(const std::int64_t tick)
    {
        return Execution_context{tick, Time_point::from_ns(tick), Duration::from_ns(1)};
    }

    System_description system{};
    Probe_script script{};
    Configuration_report report{};
    Event_queue events{64U};
    Property_store store{events, 4U};
    Component_manager manager{store, events};
};

} // namespace

TEST_F(Component_manager_test, FollowsTheLifecycleAndPublishesState)
{
    Testing::add_probe(system, "a", "", 1);
    bring_up();
    EXPECT_EQ(std::get<std::uint32_t>(read("/components/a/status").value), static_cast<std::uint32_t>(State::enabled));
    EXPECT_TRUE(manager.execute(0U, at(1)).is_ok());
    EXPECT_EQ(read("/a").quality, Quality::valid);
    EXPECT_TRUE(manager.disable(0U, {}).is_ok());
    EXPECT_EQ(read("/a").quality, Quality::invalid); // nothing refreshes it any more
    EXPECT_TRUE(manager.reset(0U, {}).is_ok());
    manager.shut_down(0U, {});
    manager.shut_down(0U, {}); // no second call
    const std::vector<std::string> expected{"a.configure", "a.initialize", "a.enable",  "a@1",
                                            "a.disable",   "a.reset",      "a.shutdown"};
    EXPECT_EQ(script.calls, expected);
}

TEST_F(Component_manager_test, RejectedOperationsNeverReachTheComponent)
{
    Testing::add_probe(system, "a", "", 1);
    ASSERT_TRUE(configure().is_ok());
    script.calls.clear();
    EXPECT_EQ(manager.execute(0U, at(0)).code(), Status_code::invalid_state);
    EXPECT_EQ(manager.enable(0U, {}).code(), Status_code::invalid_state);
    EXPECT_EQ(manager.disable(0U, {}).code(), Status_code::invalid_state);
    EXPECT_EQ(manager.reset(0U, {}).code(), Status_code::invalid_state);
    EXPECT_EQ(manager.initialize(7U, {}).code(), Status_code::not_found);
    EXPECT_TRUE(script.calls.empty());
    EXPECT_EQ(manager.state(0U), State::configured);
    EXPECT_EQ(events.count(Event_code::transition_rejected), 4);
}

TEST_F(Component_manager_test, ExecutionFaultInvalidatesOutputsAndCanBeReset)
{
    Testing::add_probe(system, "a", "", 1);
    bring_up();
    ASSERT_TRUE(manager.execute(0U, at(0)).is_ok());
    script.fail_call = "a.execute";
    script.fail_at = 1;
    EXPECT_EQ(manager.execute(0U, at(1)).code(), Status_code::component_fault);
    EXPECT_EQ(manager.state(0U), State::faulted);
    EXPECT_EQ(read("/a").quality, Quality::invalid);
    EXPECT_EQ(events.count(Event_code::component_fault), 1);
    EXPECT_EQ(manager.execute(0U, at(2)).code(), Status_code::invalid_state);
    EXPECT_TRUE(manager.reset(0U, {}).is_ok());
    EXPECT_TRUE(manager.enable(0U, {}).is_ok());
    EXPECT_TRUE(manager.execute(0U, at(3)).is_ok());
    EXPECT_EQ(read("/a").quality, Quality::valid);
}

TEST_F(Component_manager_test, HealthChangesAreEventsAndFailedIsAFault)
{
    Testing::add_probe(system, "a", "", 1);
    bring_up();
    script.reports["a"] = {Health::degraded, 5};
    EXPECT_TRUE(manager.execute(0U, at(0)).is_ok());
    EXPECT_TRUE(manager.execute(0U, at(1)).is_ok());
    EXPECT_EQ(events.count(Event_code::health_changed), 1); // on the change only
    EXPECT_EQ(manager.report(0U).detail_code, 5);
    script.reports["a"] = {Health::failed, 6};
    EXPECT_EQ(manager.execute(0U, at(2)).code(), Status_code::component_fault);
    EXPECT_EQ(events.count(Event_code::health_changed), 2);
    EXPECT_EQ(manager.state(0U), State::faulted);
}

TEST_F(Component_manager_test, InputQualityChangesAreEvents)
{
    Testing::add_probe(system, "a", "", 1);
    Testing::add_probe(system, "b", "a", 1).inputs[0].max_age = Duration::from_ns(5);
    bring_up();
    ASSERT_TRUE(manager.execute(1U, at(0)).is_ok()); // "a" has never been written: not an event
    ASSERT_TRUE(manager.execute(0U, at(1)).is_ok());
    ASSERT_TRUE(manager.execute(1U, at(1)).is_ok()); // first valid value: not an event
    EXPECT_EQ(events.size(), 0U);
    ASSERT_TRUE(manager.execute(1U, at(7)).is_ok());
    ASSERT_TRUE(manager.execute(1U, at(8)).is_ok());
    EXPECT_EQ(events.count(Event_code::input_became_stale), 1);
    ASSERT_TRUE(manager.execute(0U, at(9)).is_ok());
    ASSERT_TRUE(manager.execute(1U, at(9)).is_ok());
    EXPECT_EQ(events.count(Event_code::input_recovered), 1);
    ASSERT_TRUE(manager.disable(0U, {}).is_ok());
    ASSERT_TRUE(manager.execute(1U, at(10)).is_ok());
    EXPECT_EQ(events.count(Event_code::input_became_invalid), 1);
}

TEST_F(Component_manager_test, UnboundPortIsReported)
{
    Testing::add_probe(system, "a", "", 1).parameters.push_back({"skip-binding", "true", "1", {}});
    Testing::add_probe(system, "b", "", 1).type = "test.none";
    EXPECT_FALSE(configure().is_ok());
    ASSERT_EQ(report.size(), 2U); // both problems, not only the first
    EXPECT_NE(report[0].message.find("did not bind port 'out'"), std::string::npos) << report[0].message;
    EXPECT_NE(report[1].message.find("'test.none' could not be created"), std::string::npos) << report[1].message;
}

TEST(PortBinder, ReportsMisuse)
{
    Event_queue events{4U};
    Property_store store{events, 1U};
    Property_definition definition{};
    definition.path = "/x";
    definition.unit = Testing::probe_unit;
    ASSERT_TRUE(store.define(definition).is_ok());
    ASSERT_TRUE(store.seal().is_ok());
    Port_binder binder{store, Testing::probe_type, Component_id{1U}, {}, {{"out", {"/x", {}, false}}}};
    EXPECT_EQ(binder.first_unbound(), "in");
    Input_port<float64> input{};
    Output_port<float64> output{};
    Output_port<bool> wrong_type{};
    EXPECT_EQ(binder.bind("none", input).code(), Status_code::not_found);
    EXPECT_EQ(binder.bind("out", wrong_type).code(), Status_code::type_mismatch);
    EXPECT_TRUE(binder.bind("in", input).is_ok()); // optional and not connected
    EXPECT_FALSE(input.is_connected());
    EXPECT_EQ(binder.first_unbound(), "out");
    EXPECT_TRUE(binder.bind("out", output).is_ok());
    EXPECT_EQ(binder.bind("out", output).code(), Status_code::already_exists);
    EXPECT_EQ(binder.first_unbound(), "");
    Port_binder unconnected{store, Testing::probe_type, Component_id{1U}, {}, {}};
    EXPECT_EQ(unconnected.bind("out", output).code(), Status_code::unavailable_data);
}
