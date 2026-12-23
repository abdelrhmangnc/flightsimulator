// Vector and attitude values on their way through hosts, demo components, logs, and replay.
#include <Demo_application.h>
#include <GAF/components/Channel_ports.h>
#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/diagnostics/Event_queue.h>
#include <GAF/runtime/System.h>
#include <GAF/simulation/Mock_vehicles.h>

#include <Allocation_counter.h>
#include <Fakes.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>

using namespace GAF;

namespace
{

constexpr float64 pi{3.14159265358979323846};
constexpr float64 not_a_number{std::numeric_limits<float64>::quiet_NaN()};

// Demands and states have different orders, so that a wrong place in the list is noticed.
constexpr HAL::Channel_descriptor mixed_demands[]{{"gain", Units::one, 0.0, 2.0},
                                                  {"vector", Units::meter, -5.0, 5.0, Property_type::vector3},
                                                  {"attitude", Units::one, 0.0, 0.0, Property_type::attitude}};
constexpr HAL::Channel_descriptor mixed_states[]{{"attitude-out", Units::one, 0.0, 0.0, Property_type::attitude},
                                                 {"vector-out", Units::meter, -5.0, 5.0, Property_type::vector3},
                                                 {"gain-out", Units::one, 0.0, 2.0}};

struct Script
{
    std::vector<Sample<float64>> demands{}; // what the vehicle received
    std::vector<float64> states{};          // what it returns; empty means the demands
};

class Mixed_vehicle final : public Vehicle_adapter
{
public:
    explicit Mixed_vehicle(Script& script) : script_{script}
    {
    }
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return {};
    }
    Span<const HAL::Channel_descriptor> demands() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{mixed_demands};
    }
    Span<const HAL::Channel_descriptor> states() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{mixed_states};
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
        script_.demands.assign(demands.begin(), demands.end());
        constexpr std::array<std::size_t, 8> source{{4U, 5U, 6U, 7U, 1U, 2U, 3U, 0U}};
        for (std::size_t i{0U}; i < states.size(); ++i)
        {
            states[i] = script_.states.empty() ? demands[source.at(i)].value : script_.states.at(i);
        }
        return Status{};
    }

private:
    Script& script_;
};

// Fills its list of samples from the script.
class Mixed_sensor final : public HAL::Sensor_provider
{
public:
    explicit Mixed_sensor(const std::vector<Sample<float64>>& samples) : samples_{samples}
    {
    }
    Span<const HAL::Channel_descriptor> channels() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{mixed_states};
    }
    Status reset() noexcept override
    {
        return Status{};
    }
    Status poll(const Time_point /*now*/, const Span<Sample<float64>> samples) noexcept override
    {
        std::copy(samples_.begin(), samples_.end(), samples.begin());
        return Status{};
    }

private:
    const std::vector<Sample<float64>>& samples_;
};

class Spatial_test : public testing::Test
{
protected:
    void
    add_property(const std::string& path, const Property_value& value, const std::string& unit, const Access access)
    {
        Property_declaration property{};
        property.definition.path = path;
        property.definition.type = type_of(value);
        property.definition.default_value = value;
        property.definition.unit = find_unit(unit).value();
        property.definition.access = access;
        description.properties.push_back(property);
    }
    void add_component(const std::string& type)
    {
        add_property("/attitude-out", Attitude_value{}, "1", Access::owner_write);
        add_property("/vector-out", Vector3_value{}, "m", Access::owner_write);
        add_property("/gain-out", 0.0, "1", Access::owner_write);
        Component_description component{};
        component.id = "mixed";
        component.type = type;
        component.rate_hz = 100;
        component.on_fault = Fault_policy::isolate_component;
        for (const HAL::Channel_descriptor& channel : mixed_states)
        {
            component.outputs.push_back({std::string{channel.name}, "/" + std::string{channel.name}, {}, false, {}});
        }
        description.components.push_back(component);
        description.base_rate_hz = 100;
    }
    void start_vehicle(const Vector3_value& vector = {1.0, 2.0, 3.0})
    {
        ASSERT_TRUE(register_vehicle(registry, "test.mixed", [this] { return std::make_unique<Mixed_vehicle>(script); })
                        .is_ok());
        add_property("/gain", 1.5, "1", Access::constant);
        add_property("/vector", vector, "m", Access::constant);
        add_property("/attitude", Attitude_value{0.0, 0.6, 0.0, 0.8}, "1", Access::constant);
        add_component("test.mixed");
        for (const HAL::Channel_descriptor& channel : mixed_demands)
        {
            description.components[0].inputs.push_back(
                {std::string{channel.name}, "/" + std::string{channel.name}, {}, false, {}});
        }
        start();
    }
    void start_sensor()
    {
        ASSERT_TRUE(register_sensor(registry, "test.sensor", [this] { return std::make_unique<Mixed_sensor>(samples); })
                        .is_ok());
        add_component("test.sensor");
        start();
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

    Script script{};
    std::vector<Sample<float64>> samples{8U, {0.0, Time_point{}, Quality::valid}};
    System_description description{};
    Component_registry registry{};
    Configuration_report report{};
    Testing::Fake_time time{};
    Testing::Fake_stopwatch stopwatch{};
    System system{Services{time, stopwatch}};
};

} // namespace

TEST_F(Spatial_test, HostsKeepEveryElementInItsPlace)
{
    start_vehicle();
    ASSERT_TRUE(system.step().is_ok());
    ASSERT_EQ(script.demands.size(), 8U);
    EXPECT_EQ(system.events()->count(Event_code::component_fault), 0);
    const std::array<float64, 8> expected{{1.5, 1.0, 2.0, 3.0, 0.0, 0.6, 0.0, 0.8}};
    for (std::size_t i{0U}; i < expected.size(); ++i)
    {
        EXPECT_DOUBLE_EQ(script.demands[i].value, expected.at(i)) << i;
        EXPECT_EQ(script.demands[i].quality, Quality::valid) << i;
    }
    EXPECT_EQ(read("/attitude-out").value, Property_value(Attitude_value{0.0, 0.6, 0.0, 0.8}));
    EXPECT_EQ(read("/vector-out").value, Property_value(Vector3_value{1.0, 2.0, 3.0}));
    EXPECT_EQ(read("/gain-out").value, Property_value(1.5));
}

TEST_F(Spatial_test, OneElementOutOfRangeMakesTheWholeDemandInvalid)
{
    script.states = {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    start_vehicle({1.0, 2.0, 5.5}); // the property has no bounds, but the channel ends at 5
    ASSERT_TRUE(system.step().is_ok());
    ASSERT_EQ(script.demands.size(), 8U);
    EXPECT_EQ(system.events()->count(Event_code::component_fault), 0);
    for (std::size_t i{0U}; i < 8U; ++i)
    {
        const bool is_vector{(i >= 1U) && (i <= 3U)};
        EXPECT_EQ(script.demands[i].quality, is_vector ? Quality::invalid : Quality::valid) << i;
    }
}

TEST_F(Spatial_test, UnusableStatesAreFaults)
{
    const std::vector<std::vector<float64>> bad{
        {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 6.0, 0.0},          // vector outside its range
        {1.0, 0.0, 0.0, 0.0, 0.0, not_a_number, 0.0, 0.0}, // not a number
        {1.0, 0.0, 0.0, 0.1, 0.0, 0.0, 0.0, 0.0},          // not a unit quaternion
        {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},          // forgotten
    };
    start_vehicle();
    std::int64_t faults{0};
    for (const std::vector<float64>& states : bad)
    {
        script.states = states;
        ASSERT_TRUE(system.step().is_ok());
        ++faults;
        EXPECT_EQ(system.events()->count(Event_code::component_fault), faults);
        // Never published.
        EXPECT_EQ(read("/vector-out").value, Property_value(Vector3_value{}));
        EXPECT_EQ(read("/attitude-out").value, Property_value(Attitude_value{}));
        EXPECT_EQ(read("/vector-out").quality, Quality::invalid);
        ASSERT_TRUE(system.pause().is_ok());
        ASSERT_TRUE(system.reset().is_ok());
        ASSERT_TRUE(system.start().is_ok());
    }
}

TEST_F(Spatial_test, SampleIsAsGoodAndAsOldAsItsWorstElement)
{
    // Attitude: elements 0 to 3. Vector: 4 to 6. Gain: 7.
    samples[0U].value = 1.0;
    samples[5U].time = Time_point::from_ns(-7);
    start_sensor();
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(read("/attitude-out").quality, Quality::valid);
    EXPECT_EQ(read("/attitude-out").time.ns(), 0);
    EXPECT_EQ(read("/vector-out").quality, Quality::valid);
    EXPECT_EQ(read("/vector-out").time.ns(), -7);

    samples[6U].quality = Quality::invalid;
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(read("/attitude-out").quality, Quality::valid);
    EXPECT_EQ(read("/vector-out").quality, Quality::invalid);
    EXPECT_EQ(read("/gain-out").quality, Quality::valid);

    samples[2U].quality = Quality::never_written; // incomplete, which is worse than having no data at all
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(read("/attitude-out").quality, Quality::invalid);
}

TEST_F(Spatial_test, OtherChannelTypesAreRefused)
{
    constexpr HAL::Channel_descriptor count[]{{"count", Units::one, 0.0, 5.0, Property_type::int32}};
    constexpr HAL::Channel_descriptor vector[]{{"vector", Units::one, 0.0, 5.0, Property_type::vector3}};
    const Component_descriptor descriptor{"test.count", {}, {}, {}};
    Event_queue events{1U};
    Property_store store{events, 1U};
    Port_binder binder{store, descriptor, Component_id{1U}, {}, {}};
    EXPECT_EQ(Channel_inputs{}.bind(Span<const HAL::Channel_descriptor>{count}, binder).code(),
              Status_code::invalid_argument);
    // The mock sensor's errors would break an attitude, and the mock controller makes single numbers.
    EXPECT_EQ(Simulation::register_mock_sensor(registry, "a", Span<const HAL::Channel_descriptor>{vector}).code(),
              Status_code::invalid_argument);
    EXPECT_EQ(
        Simulation::register_mock_controller(registry, "b", {}, Span<const HAL::Channel_descriptor>{vector}).code(),
        Status_code::invalid_argument);
}

TEST_F(Spatial_test, RunningDoesNotAllocate)
{
    start_vehicle();
    script.demands.reserve(8U);
    ASSERT_TRUE(system.run(2).is_ok());
    const std::int64_t before{Testing::allocation_count()};
    ASSERT_TRUE(system.run(100).is_ok());
    EXPECT_EQ(Testing::allocation_count(), before);
    EXPECT_EQ(system.events()->count(Event_code::component_fault), 0);
}

TEST(Turntable_example, MatchesTheAnalyticSolution)
{
    const std::string directory{std::string{GAF_TEST_OUTPUT_DIRECTORY} + "/turntable"};
    std::ostringstream output{};
    ASSERT_EQ(
        Examples::run({std::string{GAF_CONFIGURATION_DIRECTORY} + "/attitude.xml", GAF_SCHEMA_DIRECTORY, directory},
                      output),
        Examples::Exit_code::success)
        << output.str();
    std::ifstream log{directory + "/properties.csv"};
    std::int64_t compared{0};
    for (std::string row{}; std::getline(log, row);)
    {
        const std::size_t name{row.find(",/arm/ned,vector3,m,")};
        if (name != std::string::npos)
        {
            const float64 angle{std::stod(row.substr(0U, name)) * 1.0e-9 * (pi / 2.0)};
            // The arm (2, 0, 0.5) turns about the body z axis, then the table is pitched up by 60 degrees.
            const float64 forward{2.0 * std::cos(angle)};
            const float64 down{0.5};
            float64 north{0.0};
            float64 east{0.0};
            float64 below{0.0};
            std::istringstream{row.substr(name + 20U)} >> north >> east >> below;
            EXPECT_NEAR(north, (forward * 0.5) + (down * std::sqrt(0.75)), 1.0e-12) << row;
            EXPECT_NEAR(east, 2.0 * std::sin(angle), 1.0e-12) << row;
            EXPECT_NEAR(below, (down * 0.5) - (forward * std::sqrt(0.75)), 1.0e-12) << row;
            ++compared;
        }
    }
    EXPECT_EQ(compared, 50);
}
