// Host, mock, and demo components inside running systems.
#include <GAF/components/Hosts.h>
#include <GAF/configuration_xml/Configuration_loader.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/demo/Demo_components.h>
#include <GAF/desktop/Desktop_file_system.h>
#include <GAF/runtime/System.h>
#include <GAF/simulation/Hold_controllers.h>
#include <GAF/simulation/Mock_services.h>
#include <GAF/simulation/Mock_vehicles.h>

#include <Fakes.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>

using namespace GAF;

namespace
{

constexpr HAL::Channel_descriptor echo_demands[]{{"demand", Units::meter, 0.0, 2.0}};
constexpr HAL::Channel_descriptor echo_states[]{{"state", Units::meter, 0.0, 10.0}};

// Its state is the demand times a factor, or zero if the demand is not valid.
class Echo_vehicle final : public Vehicle_adapter
{
public:
    explicit Echo_vehicle(const float64 factor) : factor_{factor}
    {
    }
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return {};
    }
    Span<const HAL::Channel_descriptor> demands() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{echo_demands};
    }
    Span<const HAL::Channel_descriptor> states() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{echo_states};
    }
    Status configure(const Parameter_set& /*parameters*/) override
    {
        return Status{};
    }
    Status reset() noexcept override
    {
        return Status{};
    }
    Status step(const Time_point /*now*/,
                const Duration /*step*/,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        states[0U] = (demands[0U].quality == Quality::valid) ? (demands[0U].value * factor_) : 0.0;
        return Status{};
    }

private:
    float64 factor_;
};

class Library_test : public testing::Test
{
protected:
    // Probe "source" writes 1, 2, 3, ... to the vehicle's demand, whose range ends at 2.
    void start_echo(const float64 factor)
    {
        ASSERT_TRUE(register_vehicle(registry, "test.echo", [factor] { return std::make_unique<Echo_vehicle>(factor); })
                        .is_ok());
        Testing::add_probe(description, "source", "", 1);
        Component_description& vehicle{Testing::add_probe(description, "echo", "", 1)};
        vehicle.type = "test.echo";
        vehicle.parameters.clear();
        vehicle.inputs = {{"demand", "/source", {}, false, {}}};
        vehicle.outputs = {{"state", "/echo", {}, false, {}}};
        start();
    }
    void load(const std::string& name)
    {
        Desktop::Desktop_file_system files{};
        Result<System_description> loaded{load_configuration(
            files, std::string{GAF_CONFIGURATION_DIRECTORY} + "/" + name, GAF_SCHEMA_DIRECTORY, report)};
        ASSERT_TRUE(loaded.is_ok());
        description = loaded.value();
        channels = Simulation::create_channels(description.channels, report);
        ASSERT_TRUE(Demo::register_demo_components(registry, channels).is_ok());
        ASSERT_TRUE(Simulation::register_mock_vehicles(registry).is_ok());
        ASSERT_TRUE(Simulation::register_hold_controllers(registry).is_ok());
    }
    void start()
    {
        ASSERT_TRUE(system.configure(description, registry, report).is_ok()) << to_text(report.at(0U));
        ASSERT_TRUE(system.initialize().is_ok());
        ASSERT_TRUE(system.start().is_ok());
    }
    Sample<Property_value> read(const std::string& path)
    {
        const Property_store& store{*system.properties()};
        return store.sample(store.find(path).value()).value();
    }
    // Every configured property after each of a number of ticks.
    std::vector<Property_value> record(const std::int64_t ticks)
    {
        std::vector<Property_value> values{};
        for (std::int64_t tick{0}; tick < ticks; ++tick)
        {
            EXPECT_TRUE(system.step().is_ok());
            for (const Property_declaration& property : description.properties)
            {
                values.push_back(read(property.definition.path).value);
                values.emplace_back(static_cast<std::int32_t>(read(property.definition.path).quality));
            }
        }
        return values;
    }
    void expect_same_after_reset(const std::int64_t ticks)
    {
        const std::vector<Property_value> first{record(ticks)};
        ASSERT_TRUE(system.pause().is_ok());
        ASSERT_TRUE(system.reset().is_ok());
        ASSERT_TRUE(system.start().is_ok());
        EXPECT_EQ(record(ticks), first);
    }
    // The vehicle of an example alone, with these demands. They either last, or come once at the start and go
    // stale half a second later.
    void start_vehicle(const std::string& name,
                       const std::map<std::string, float64>& demands,
                       const Access access = Access::constant)
    {
        load(name);
        start_vehicle_with(demands, access);
    }
    void start_vehicle_with(const std::map<std::string, float64>& demands, const Access access)
    {
        description.components = {Component_description{component("vehicle")}};
        for (Property_declaration& property : description.properties)
        {
            const auto demand = demands.find(property.definition.path);
            if (demand != demands.end())
            {
                property.definition.access = access;
                property.definition.default_value = demand->second;
            }
        }
        start();
    }
    // One of the hold controllers of helicopter-hold.xml alone. A measurement either lasts, or comes once at
    // the start and goes stale.
    void start_hold(const std::string& axis,
                    const float64 measured,
                    const float64 target,
                    const Access access = Access::constant)
    {
        load("helicopter-hold.xml");
        description.components = {Component_description{component(axis + "-hold")}};
        for (Property_declaration& property : description.properties)
        {
            if (property.definition.path == ("/measured/" + axis))
            {
                property.definition.access = access;
                property.definition.default_value = measured;
            }
            else if (property.definition.path == ("/target/" + axis))
            {
                property.definition.default_value = target;
            }
            else
            {
                // Not used by this controller, or its demand.
            }
        }
        start();
        ASSERT_TRUE(system.step().is_ok());
    }
    float64 number(const std::string& path)
    {
        return std::get<float64>(read(path).value);
    }
    void expect_tightest_turn(const float64 speed)
    {
        start_vehicle("boat.xml", {{"/demand/speed", speed}, {"/demand/turn-rate", 0.5}});
        ASSERT_TRUE(system.run(6000).is_ok()); // a minute, 20 response times
        EXPECT_NEAR(number("/true/speed"), speed, 1.0e-6);
        const float64 heading{number("/true/heading")};
        ASSERT_TRUE(system.run(100).is_ok());
        // In one second it turns by speed over radius, which is less than the demand.
        const float64 turned{std::remainder(number("/true/heading") - heading, 6.283185307179586)};
        EXPECT_NEAR(turned, std::abs(speed) / 8.0, 1.0e-6);
        // Over ground it moves with its speed through the water plus the current.
        EXPECT_NEAR(number("/true/velocity-north"), (speed * std::cos(number("/true/heading"))) - 0.3, 1.0e-6);
        EXPECT_NEAR(number("/true/velocity-east"), (speed * std::sin(number("/true/heading"))) + 0.4, 1.0e-6);
    }
    Component_description& component(const std::string& id)
    {
        return *std::find_if(description.components.begin(), description.components.end(),
                             [&id](const Component_description& candidate) { return candidate.id == id; });
    }

    System_description description{};
    Configuration_report report{};
    HAL::Byte_channels channels{};
    Testing::Probe_script script{};
    Component_registry registry{Testing::make_probe_registry(script)};
    Testing::Fake_time time{};
    Testing::Fake_stopwatch stopwatch{};
    System system{Services{time, stopwatch}};
};

} // namespace

TEST_F(Library_test, DemandOutsideItsRangeIsNotPassedOnAsValid)
{
    start_echo(1.0);
    ASSERT_TRUE(system.run(2).is_ok());
    EXPECT_DOUBLE_EQ(std::get<float64>(read("/echo").value), 2.0); // the limit itself is allowed
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_DOUBLE_EQ(std::get<float64>(read("/echo").value), 0.0);
}

TEST_F(Library_test, StateOutsideItsRangeIsAFault)
{
    start_echo(6.0);
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(system.step().code(), Status_code::component_fault); // 12 is above 10
    EXPECT_EQ(read("/echo").quality, Quality::invalid);
    EXPECT_DOUBLE_EQ(std::get<float64>(read("/echo").value), 6.0); // never published
}

TEST_F(Library_test, UnreadableMessagesAreFaults)
{
    for (const std::string& message : {std::string{"not a number\n"}, std::string(100U, '7')})
    {
        load("signals.xml");
        ASSERT_TRUE(channels.at("link") != nullptr);
        component("sender").phase_ticks = 9; // leaves the first message to this test
        component("receiver").order.clear();
        component("receiver").on_fault = Fault_policy::isolate_component;
        registry = Testing::make_probe_registry(script);
        System damaged{Services{time, stopwatch}};
        // A smaller channel could not hold the message at once.
        channels["link"] = std::make_unique<Simulation::Loopback_channel>(256U);
        ASSERT_TRUE(Demo::register_demo_components(registry, channels).is_ok());
        ASSERT_TRUE(damaged.configure(description, registry, report).is_ok()) << to_text(report.at(0U));
        ASSERT_TRUE(damaged.initialize().is_ok());
        ASSERT_TRUE(damaged.start().is_ok());
        ASSERT_TRUE(channels.at("link")->try_send(Span<const char>{message.data(), message.size()}).is_ok());
        ASSERT_TRUE(damaged.step().is_ok());
        EXPECT_EQ(damaged.events()->count(Event_code::component_fault), 1) << message;
        registry = Testing::make_probe_registry(script);
    }
}

TEST_F(Library_test, BoatDriftsButCannotTurnWithoutSpeed)
{
    start_vehicle("boat.xml", {{"/demand/speed", 0.0}, {"/demand/turn-rate", 0.5}});
    ASSERT_TRUE(system.run(1000).is_ok()); // 10 s
    EXPECT_DOUBLE_EQ(number("/true/heading"), 0.0);
    EXPECT_DOUBLE_EQ(number("/true/speed"), 0.0);
    EXPECT_NEAR(number("/true/north"), -3.0, 1.0e-9); // only the current
    EXPECT_NEAR(number("/true/east"), 4.0, 1.0e-9);
}

TEST_F(Library_test, BoatThatLosesItsDemandsComesToRestInTheWater)
{
    start_vehicle("boat.xml", {{"/demand/speed", 4.0}, {"/demand/turn-rate", 0.5}}, Access::external_write);
    ASSERT_TRUE(system.run(50).is_ok());
    EXPECT_GT(number("/true/speed"), 0.5);
    ASSERT_TRUE(system.run(10000).is_ok());
    EXPECT_NEAR(number("/true/speed"), 0.0, 1.0e-6);
    EXPECT_NEAR(number("/true/velocity-north"), -0.3, 1.0e-6); // only the current
    EXPECT_NEAR(number("/true/velocity-east"), 0.4, 1.0e-6);
}

TEST_F(Library_test, BoatTurnsNoTighterThanItsRadius)
{
    expect_tightest_turn(2.0);
}

TEST_F(Library_test, BoatTurnsInReverseToo)
{
    expect_tightest_turn(-1.0);
}

TEST_F(Library_test, BoatRepeatsAfterReset)
{
    // A slow turn, which the turning radius does not limit even in the first step.
    start_vehicle("boat.xml", {{"/demand/speed", 2.0}, {"/demand/turn-rate", 0.05}});
    expect_same_after_reset(500);
}

TEST_F(Library_test, HelicopterStaysOnTheGroundUntilItsRotorIsUpToSpeed)
{
    start_vehicle("helicopter.xml", {{"/demand/speed-forward", 10.0},
                                     {"/demand/speed-right", 5.0},
                                     {"/demand/climb-rate", 2.0},
                                     {"/demand/turn-rate", 0.5}});
    ASSERT_TRUE(system.run(500).is_ok());
    EXPECT_NEAR(number("/true/rotor-speed"), 0.5, 1.0e-9);
    ASSERT_TRUE(system.run(490).is_ok()); // 9.9 s of 10 s
    for (const char* const state : {"north", "east", "height", "heading", "climb-rate"})
    {
        EXPECT_DOUBLE_EQ(number(std::string{"/true/"} + state), 0.0) << state;
    }
    ASSERT_TRUE(system.run(110).is_ok()); // one second later
    EXPECT_DOUBLE_EQ(number("/true/rotor-speed"), 1.0);
    EXPECT_GT(number("/true/height"), 0.5);
    EXPECT_GT(number("/true/heading"), 0.1);
}

TEST_F(Library_test, HelicopterDoesNotSlideOrTurnOnTheGround)
{
    start_vehicle("helicopter.xml", {{"/demand/speed-forward", 10.0},
                                     {"/demand/speed-right", 5.0},
                                     {"/demand/climb-rate", -1.0},
                                     {"/demand/turn-rate", 0.5}});
    ASSERT_TRUE(system.run(3000).is_ok());
    for (const char* const state : {"north", "east", "height", "heading", "velocity-north", "climb-rate"})
    {
        EXPECT_DOUBLE_EQ(number(std::string{"/true/"} + state), 0.0) << state;
    }
}

TEST_F(Library_test, HelicopterFliesAlongItsOwnAxes)
{
    start_vehicle("helicopter.xml", {{"/demand/speed-forward", 10.0},
                                     {"/demand/speed-right", 5.0},
                                     {"/demand/climb-rate", 2.0},
                                     {"/demand/turn-rate", 0.1}});
    ASSERT_TRUE(system.run(4000).is_ok()); // 30 response times after the start of the flight
    const float64 north_part{std::cos(number("/true/heading"))};
    const float64 east_part{std::sin(number("/true/heading"))};
    EXPECT_NEAR(number("/true/velocity-north"), (10.0 * north_part) - (5.0 * east_part), 1.0e-6);
    EXPECT_NEAR(number("/true/velocity-east"), (10.0 * east_part) + (5.0 * north_part), 1.0e-6);
    EXPECT_NEAR(number("/true/climb-rate"), 2.0, 1.0e-6);
    // At its ceiling it stops climbing, but goes on flying.
    ASSERT_TRUE(system.run(26000).is_ok());
    EXPECT_DOUBLE_EQ(number("/true/height"), 500.0);
    EXPECT_DOUBLE_EQ(number("/true/climb-rate"), 0.0);
}

TEST_F(Library_test, HelicopterThatLosesItsDemandsHovers)
{
    load("helicopter.xml");
    component("vehicle").parameters = {{"spin-up-time", "0.1", "s", {}}};
    start_vehicle_with({{"/demand/speed-forward", 20.0},
                        {"/demand/speed-right", 5.0},
                        {"/demand/climb-rate", 4.0},
                        {"/demand/turn-rate", 0.5}},
                       Access::external_write);
    ASSERT_TRUE(system.run(50).is_ok());
    EXPECT_GT(number("/true/velocity-north"), 1.0);
    ASSERT_TRUE(system.run(5000).is_ok());
    EXPECT_GT(number("/true/height"), 0.5); // still in the air
    for (const char* const state : {"velocity-north", "velocity-east", "climb-rate"})
    {
        EXPECT_NEAR(number(std::string{"/true/"} + state), 0.0, 1.0e-6) << state;
    }
}

TEST_F(Library_test, HelicopterLoopRepeatsAfterReset)
{
    load("helicopter.xml");
    start();
    expect_same_after_reset(2500); // it is in the air by then
}

TEST_F(Library_test, HeightHoldDemandsTheErrorOverItsTimeConstant)
{
    start_hold("height", 20.0, 22.0);
    EXPECT_DOUBLE_EQ(number("/demand/climb-rate"), 0.5);
}

TEST_F(Library_test, HeightHoldLimitsItsDemand)
{
    start_hold("height", 400.0, 10.0);
    EXPECT_DOUBLE_EQ(number("/demand/climb-rate"), -3.0);
}

TEST_F(Library_test, HeadingHoldTurnsTheShorterWay)
{
    start_hold("heading", 3.0, -3.0);
    EXPECT_NEAR(number("/demand/turn-rate"), (6.283185307179586 - 6.0) / 4.0, 1.0e-12);
}

TEST_F(Library_test, HoldDemandsNothingOnceItsMeasurementIsLost)
{
    start_hold("height", 0.0, 100.0, Access::external_write);
    EXPECT_DOUBLE_EQ(number("/demand/climb-rate"), 3.0);
    ASSERT_TRUE(system.run(50).is_ok());
    EXPECT_DOUBLE_EQ(number("/demand/climb-rate"), 0.0);
    EXPECT_EQ(read("/demand/climb-rate").quality, Quality::valid);
}

TEST_F(Library_test, HelicopterReachesAndHoldsItsTargets)
{
    load("helicopter-hold.xml");
    start();
    float64 highest{0.0};
    for (int tick{0}; tick < 6000; ++tick)
    {
        ASSERT_TRUE(system.step().is_ok());
        highest = std::max(highest, number("/true/height"));
        if (tick >= 4500)
        {
            ASSERT_NEAR(number("/true/height"), 30.0, 0.2) << tick;
            ASSERT_NEAR(number("/true/heading"), -1.5, 0.01) << tick;
        }
    }
    EXPECT_LT(highest, 30.5); // hardly overshoots
}

// The same controller, unchanged, for a vehicle of another kind.
TEST_F(Library_test, HeadingHoldSteersTheBoat)
{
    load("helicopter-hold.xml");
    const Component_description hold{component("heading-hold")};
    const Property_declaration target{*std::find_if(description.properties.begin(), description.properties.end(),
                                                    [](const Property_declaration& property)
                                                    { return property.definition.path == "/target/heading"; })};
    registry = Testing::make_probe_registry(script);
    load("boat.xml");
    description.components = {hold, Component_description{component("vehicle")},
                              Component_description{component("sensor")}};
    description.properties.push_back(target);
    for (Property_declaration& property : description.properties)
    {
        if (property.definition.path == "/demand/speed")
        {
            property.definition.access = Access::constant;
            property.definition.default_value = 2.0;
        }
    }
    start();
    ASSERT_TRUE(system.run(9000).is_ok());
    EXPECT_NEAR(number("/true/heading"), -1.5, 0.05);
}

TEST_F(Library_test, VehicleLoopRepeatsAfterReset)
{
    load("rover.xml");
    for (Parameter_setting& parameter : component("sensor").parameters)
    {
        parameter.text = (parameter.name == "dropout-interval") ? "7" : parameter.text;
    }
    start();
    expect_same_after_reset(100); // 50 measurements, so the count of 7 does not come out even
}

TEST_F(Library_test, MessageLoopRepeatsAfterReset)
{
    load("signals.xml");
    // A receiver at half the sender's rate leaves many messages waiting in the channel.
    component("receiver").rate_hz = 5;
    start();
    expect_same_after_reset(305);
}

TEST_F(Library_test, FilterDoesNotPassOffOldDataAsNew)
{
    load("signals.xml");
    start();
    ASSERT_TRUE(system.run(200).is_ok());
    EXPECT_EQ(read("/signal/smooth").quality, Quality::valid);
    ASSERT_TRUE(system.run(50).is_ok()); // the signal has been silent for half a second
    EXPECT_EQ(read("/signal/smooth").quality, Quality::invalid);
    ASSERT_TRUE(system.run(60).is_ok());
    EXPECT_EQ(read("/signal/smooth").quality, Quality::valid);
}

TEST_F(Library_test, DemoComponentsRejectUnknownNames)
{
    load("signals.xml");
    for (Component_description& candidate : description.components)
    {
        for (Parameter_setting& parameter : candidate.parameters)
        {
            const bool is_name{(parameter.name == "shape") || (parameter.name == "fault") ||
                               (parameter.name == "channel")};
            parameter.text = is_name ? "unknown" : parameter.text;
        }
    }
    EXPECT_FALSE(system.configure(description, registry, report).is_ok());
    EXPECT_EQ(report.size(), 4U); // generator, interruption, sender, and receiver
}
