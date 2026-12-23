// Injects faults, at random and one at a time, and checks that none is lost and that every system
// ends in order.
#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/runtime/System.h>

#include <Allocation_counter.h>
#include <Fakes.h>
#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <random>

using namespace GAF;

namespace
{

// Shared by all components of one random run.
struct Chaos
{
    std::mt19937 random{};
    std::uint32_t one_in{0U}; // chance that a call fails; zero means never
    std::int64_t injected{0};
    std::array<std::int64_t, 6> injected_by_operation{};
    std::int64_t misuse{0}; // calls that the lifecycle does not allow
    std::int64_t alive{0};  // configured, but not yet shut down

    std::uint32_t below(const std::uint32_t limit)
    {
        return static_cast<std::uint32_t>(random() % limit);
    }
};

// Fails at random, and keeps its own record of the lifecycle to check the framework against.
class Chaotic final : public Component
{
public:
    explicit Chaotic(Chaos& chaos) : chaos_{chaos}
    {
    }
    Status configure(const Parameter_set& /*parameters*/, Port_binder& ports) override
    {
        expect(state_ == State::created);
        static_cast<void>(ports.bind("in", input_));
        static_cast<void>(ports.bind("out", output_));
        const Status outcome{decide(0U, State::configured)};
        chaos_.alive += outcome.is_ok() ? 1 : 0;
        return outcome;
    }
    Status initialize() override
    {
        expect(state_ == State::configured);
        return decide(1U, State::initialized);
    }
    Status enable() noexcept override
    {
        expect(state_ == State::initialized);
        return decide(2U, State::enabled);
    }
    Status execute(const Execution_context& context) noexcept override
    {
        expect(state_ == State::enabled);
        const Sample<float64> sample{input_.read(context.now)};
        const Status written{output_.write(sample.value + 1.0, context.now)};
        return written.is_ok() ? decide(3U, State::enabled) : written;
    }
    Status disable() noexcept override
    {
        expect(state_ == State::enabled);
        return decide(4U, State::initialized);
    }
    Status reset() noexcept override
    {
        expect((state_ == State::initialized) || (state_ == State::failed));
        return decide(5U, State::initialized);
    }
    void shutdown() noexcept override
    {
        expect((state_ != State::created) && (state_ != State::shut_down));
        chaos_.alive -= was_configured_ ? 1 : 0;
        state_ = State::shut_down;
    }
    Component_report report() const noexcept override
    {
        return Component_report{};
    }

private:
    enum class State
    {
        created,
        configured,
        initialized,
        enabled,
        failed,
        shut_down
    };
    void expect(const bool is_allowed) noexcept
    {
        chaos_.misuse += is_allowed ? 0 : 1;
    }
    Status decide(const std::size_t operation, const State next) noexcept
    {
        const bool fails{(chaos_.one_in > 0U) && (chaos_.below(chaos_.one_in) == 0U)};
        chaos_.injected += fails ? 1 : 0;
        chaos_.injected_by_operation[operation] += fails ? 1 : 0;
        state_ = fails ? State::failed : next;
        was_configured_ = was_configured_ || (next == State::configured && !fails);
        return fails ? Status{Status_code::unavailable_data} : Status{};
    }

    Chaos& chaos_;
    State state_{State::created};
    bool was_configured_{false};
    Input_port<float64> input_{};
    Output_port<float64> output_{};
};

const Component_descriptor chaotic_type{"test.chaotic",
                                        {},
                                        Span<const Port_descriptor>{Testing::probe_inputs},
                                        Span<const Port_descriptor>{Testing::probe_outputs}};

// A random system. Inputs come from earlier components, or from any component if delayed.
System_description random_system(Chaos& chaos)
{
    System_description description{};
    description.base_rate_hz = 100;
    description.diagnostics.event_queue_capacity = 16; // small, so that it also overflows
    const std::uint32_t count{2U + chaos.below(6U)};
    for (std::uint32_t i{0U}; i < count; ++i)
    {
        constexpr std::array<std::int32_t, 4> rates{100, 50, 20, 10};
        const bool is_delayed{chaos.below(2U) == 0U};
        const std::uint32_t choices{is_delayed ? count : i};
        const std::uint32_t source{(choices > 0U) ? chaos.below(choices) : 0U};
        const std::string name{"c" + std::to_string(i)};
        Component_description& component{Testing::add_probe(description, name, "", rates.at(chaos.below(4U)))};
        component.type = "test.chaotic";
        component.parameters.clear();
        component.on_fault = (chaos.below(4U) == 0U) ? Fault_policy::shut_down_system : Fault_policy::isolate_component;
        if (choices > 0U)
        {
            component.inputs.push_back(
                {"in", "/c" + std::to_string(source), Duration::from_ns(50'000'000), is_delayed, {}});
        }
    }
    return description;
}

// Whatever happened, a component that is not running must not appear to provide data.
void expect_only_running_components_provide_data(System& system, const System_description& description)
{
    for (std::size_t i{0U}; i < description.components.size(); ++i)
    {
        const Property_store& store{*system.properties()};
        const Property_id output{store.find("/c" + std::to_string(i)).value()};
        if (system.components()->state(i) != Component_state::enabled)
        {
            EXPECT_NE(store.sample(output).value().quality, Quality::valid) << i;
        }
    }
}

void do_something(System& system, Chaos& chaos)
{
    const std::string component{"c" + std::to_string(chaos.below(8U))}; // may not exist
    switch (chaos.below(8U))
    {
    case 0U:
        static_cast<void>(system.pause());
        break;
    case 1U:
        static_cast<void>(system.reset());
        break;
    case 2U:
        static_cast<void>(system.enable_component(component));
        break;
    case 3U:
        static_cast<void>(system.disable_component(component));
        break;
    case 4U:
        static_cast<void>(system.initialize());
        break;
    case 5U:
        static_cast<void>(system.start());
        break;
    default:
    {
        const std::int64_t before{Testing::allocation_count()};
        static_cast<void>(system.run(chaos.below(20U)));
        EXPECT_EQ(Testing::allocation_count(), before);
        break;
    }
    }
}

} // namespace

TEST(RandomFaults, NoneIsLostAndEverySystemEndsInOrder)
{
    std::array<std::int64_t, 6> injected_by_operation{};
    std::int64_t faulted_systems{0};
    std::int64_t surviving_systems{0};
    for (std::uint32_t seed{1U}; seed <= 500U; ++seed)
    {
        SCOPED_TRACE(seed);
        Chaos chaos{};
        chaos.random.seed(seed);
        const System_description description{random_system(chaos)};
        chaos.one_in = (seed % 5U == 0U) ? 5U : 100U;
        Component_registry registry{};
        ASSERT_TRUE(registry.add(chaotic_type, [&chaos] { return std::make_unique<Chaotic>(chaos); }).is_ok());
        Testing::Fake_time time{};
        Testing::Fake_stopwatch stopwatch{};
        System system{Services{time, stopwatch}};
        Configuration_report report{};
        const Status configured{system.configure(description, registry, report)};
        ASSERT_EQ(configured.is_ok(), report.empty());
        static_cast<void>(system.initialize());
        static_cast<void>(system.start());
        for (std::int32_t action{0}; action < 60; ++action)
        {
            do_something(system, chaos);
            expect_only_running_components_provide_data(system, description);
            if (system.state() == System_state::faulted)
            {
                EXPECT_EQ(chaos.alive, 0) << "a faulted system must have shut its components down";
            }
        }
        (system.state() == System_state::faulted) ? ++faulted_systems : ++surviving_systems;
        system.shut_down();
        EXPECT_EQ(system.state(), System_state::shut_down);
        EXPECT_EQ(chaos.alive, 0);
        EXPECT_EQ(chaos.misuse, 0);
        EXPECT_EQ(system.events()->count(Event_code::component_fault), chaos.injected);
        for (std::size_t i{0U}; i < injected_by_operation.size(); ++i)
        {
            injected_by_operation.at(i) += chaos.injected_by_operation.at(i);
        }
        if (testing::Test::HasFailure())
        {
            return; // one seed is enough to investigate
        }
    }
    // Shows that the test reached what it claims to test.
    for (const std::int64_t injected : injected_by_operation)
    {
        EXPECT_GT(injected, 10);
    }
    EXPECT_GT(faulted_systems, 50);
    EXPECT_GT(surviving_systems, 50);
}

// ---- Faults behind the host interfaces ----

namespace
{

constexpr HAL::Channel_descriptor reading[]{{"reading", Units::meter, -10.0, 10.0}};

struct Sensor_script
{
    Sample<float64> sample{};
    Status outcome{};
    Status reset_outcome{};
};

class Scripted_sensor final : public HAL::Sensor_provider
{
public:
    explicit Scripted_sensor(const Sensor_script& script) : script_{script}
    {
    }
    Span<const HAL::Channel_descriptor> channels() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{reading};
    }
    Status reset() noexcept override
    {
        return script_.reset_outcome;
    }
    Status poll(const Time_point /*now*/, const Span<Sample<float64>> samples) noexcept override
    {
        samples[0U] = script_.sample;
        return script_.outcome;
    }

private:
    const Sensor_script& script_;
};

class Sensor_fault : public testing::Test
{
protected:
    Sensor_fault()
    {
        EXPECT_TRUE(
            register_sensor(registry, "test.sensor", [this] { return std::make_unique<Scripted_sensor>(sensor); })
                .is_ok());
        Component_description& source{Testing::add_probe(description, "sensor", "", 100)};
        source.type = "test.sensor";
        source.parameters.clear();
        source.outputs = {{"reading", "/sensor", {}, false, {}}};
        source.on_fault = Fault_policy::isolate_component;
        Testing::add_probe(description, "reader", "sensor", 100).inputs[0].max_age = Duration::from_ns(20'000'000);
        description.base_rate_hz = 100;
        system.add_sink(sink);
        sensor.sample = {1.0, Time_point{}, Quality::valid};
    }
    Status start()
    {
        Status status{system.configure(description, registry, report)};
        status = status.is_ok() ? system.initialize() : status;
        return status.is_ok() ? system.start() : status;
    }
    Quality sensor_quality()
    {
        const Property_store& store{*system.properties()};
        return store.sample(store.find("/sensor").value()).value().quality;
    }

    Sensor_script sensor{};
    Testing::Probe_script script{};
    System_description description{};
    Component_registry registry{Testing::make_probe_registry(script)};
    Configuration_report report{};
    Testing::Fake_time time{};
    Testing::Fake_stopwatch stopwatch{};
    Testing::Collecting_sink sink{};
    System system{Services{time, stopwatch}};
};

} // namespace

TEST_F(Sensor_fault, ErrorIsolatesTheSensorAndWarnsTheReader)
{
    ASSERT_TRUE(start().is_ok());
    ASSERT_TRUE(system.step().is_ok());
    sensor.outcome = Status{Status_code::io_error};
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sink.count(Event_code::component_isolated), 1);
    EXPECT_EQ(sink.count(Event_code::input_became_invalid), 1);
    EXPECT_EQ(sensor_quality(), Quality::invalid);
}

TEST_F(Sensor_fault, FrozenSensorIsNoticedByAge)
{
    ASSERT_TRUE(start().is_ok());
    ASSERT_TRUE(system.run(3).is_ok()); // the same sample, taken at time zero, every time
    EXPECT_EQ(sink.count(Event_code::input_became_stale), 0);
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sink.count(Event_code::input_became_stale), 1);
}

TEST_F(Sensor_fault, SensorWithAClockThatIsAheadIsNotTrusted)
{
    sensor.sample.time = Time_point::from_ns(1'000'000'000'000);
    ASSERT_TRUE(start().is_ok());
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sink.count(Event_code::input_became_invalid), 1);
}

TEST_F(Sensor_fault, ImpossibleValuesAreNeverPublished)
{
    for (const float64 value :
         {11.0, -11.0, std::numeric_limits<float64>::quiet_NaN(), std::numeric_limits<float64>::infinity()})
    {
        sensor.sample.value = value;
        System fresh{Services{time, stopwatch}};
        ASSERT_TRUE(fresh.configure(description, registry, report).is_ok());
        ASSERT_TRUE(fresh.initialize().is_ok());
        ASSERT_TRUE(fresh.start().is_ok());
        ASSERT_TRUE(fresh.step().is_ok());
        EXPECT_EQ(fresh.events()->count(Event_code::component_fault), 1) << value;
        const Property_store& store{*fresh.properties()};
        EXPECT_EQ(store.sample(store.find("/sensor").value()).value().quality, Quality::invalid) << value;
    }
}

TEST_F(Sensor_fault, MissingDataIsNotAFault)
{
    sensor.sample.quality = Quality::never_written;
    ASSERT_TRUE(start().is_ok());
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sensor_quality(), Quality::never_written);
    sensor.sample.quality = Quality::valid;
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sensor_quality(), Quality::valid);
    sensor.sample.quality = Quality::invalid;
    ASSERT_TRUE(system.step().is_ok());
    EXPECT_EQ(sensor_quality(), Quality::invalid);
    EXPECT_EQ(sink.count(Event_code::component_fault), 0);
}

TEST_F(Sensor_fault, SensorThatCannotStartStopsTheSystem)
{
    sensor.reset_outcome = Status{Status_code::io_error};
    EXPECT_EQ(start().code(), Status_code::component_fault);
    EXPECT_EQ(system.state(), System_state::faulted);
}

// ---- Descriptions built in code, which no schema has checked ----

TEST(UncheckedDescription, ProblemsAreReported)
{
    struct Case
    {
        const char* name;
        void (*damage)(System_description&);
    };
    const Case cases[]{
        {"wrong type of default",
         [](System_description& system)
         {
             system.properties[0].definition.default_value = true;
         }},
        {"default not finite",
         [](System_description& system)
         {
             system.properties[0].definition.default_value = std::numeric_limits<float64>::quiet_NaN();
         }},
        {"malformed path",
         [](System_description& system)
         {
             system.properties[0].definition.path = "a";
         }},
        {"bounds reversed",
         [](System_description& system)
         {
             system.properties[0].definition.minimum = 1.0;
             system.properties[0].definition.maximum = -1.0;
         }},
        {"parameter twice",
         [](System_description& system)
         {
             system.components[0].parameters.push_back(system.components[0].parameters[0]);
         }},
        {"component twice",
         [](System_description& system)
         {
             system.components.push_back(system.components[0]);
         }},
        {"base rate zero",
         [](System_description& system)
         {
             system.base_rate_hz = 0;
         }},
        {"base rate negative",
         [](System_description& system)
         {
             system.base_rate_hz = -100;
         }},
        {"rate zero",
         [](System_description& system)
         {
             system.components[0].rate_hz = 0;
         }},
        {"rate negative",
         [](System_description& system)
         {
             system.components[0].rate_hz = -10;
         }},
        {"phase negative",
         [](System_description& system)
         {
             system.components[0].phase_ticks = -1;
         }},
        {"budget negative",
         [](System_description& system)
         {
             system.components[0].budget = Duration::from_ns(-1);
         }},
        {"max-age negative",
         [](System_description& system)
         {
             system.components[1].inputs[0].max_age = Duration::from_ns(-1);
         }},
        {"event queue empty",
         [](System_description& system)
         {
             system.diagnostics.event_queue_capacity = 0;
         }},
        {"external queue negative",
         [](System_description& system)
         {
             system.diagnostics.external_write_capacity = -1;
         }},
        {"log queue negative",
         [](System_description& system)
         {
             system.logging.queue_capacity = -1;
         }},
        {"record rate zero",
         [](System_description& system)
         {
             system.logging.recordings = {{"/a", 0, {}}};
         }},
        {"duration negative",
         [](System_description& system)
         {
             system.simulation.duration = Duration::from_ns(-1);
         }},
        {"base rate too high",
         [](System_description& system)
         {
             system.base_rate_hz = 2'000'000'000;
         }},
    };
    for (const Case& test : cases)
    {
        SCOPED_TRACE(test.name);
        Testing::Probe_script script{};
        const Component_registry registry{Testing::make_probe_registry(script)};
        System_description description{};
        description.base_rate_hz = 100;
        Testing::add_probe(description, "a", "", 100);
        Testing::add_probe(description, "b", "a", 100);
        test.damage(description);
        Testing::Fake_time time{};
        Testing::Fake_stopwatch stopwatch{};
        System system{Services{time, stopwatch}};
        Configuration_report report{};
        EXPECT_FALSE(system.configure(description, registry, report).is_ok());
        EXPECT_FALSE(report.empty());
    }
}
