// The JSBSim airplane inside running systems. Built only with GAF_JSBSIM=ON.
#include <Demo_application.h>
#include <GAF/jsbsim/Jsbsim_vehicle.h>
#include <GAF/runtime/System.h>

#include <FGFDMExec.h>
#include <Fakes.h>
#include <gtest/gtest.h>
#include <initialization/FGInitialCondition.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

using namespace GAF;

namespace
{

constexpr float64 meters_per_foot{0.3048};
const std::array<const char*, 4> controls{"aileron", "elevator", "rudder", "throttle"};
const std::array<std::pair<const char*, const char*>, 13> states{{{"north", "m"},
                                                                  {"east", "m"},
                                                                  {"height", "m"},
                                                                  {"latitude", "rad"},
                                                                  {"longitude", "rad"},
                                                                  {"roll", "rad"},
                                                                  {"pitch", "rad"},
                                                                  {"heading", "rad"},
                                                                  {"roll-rate", "rad/s"},
                                                                  {"pitch-rate", "rad/s"},
                                                                  {"yaw-rate", "rad/s"},
                                                                  {"airspeed", "m/s"},
                                                                  {"climb-rate", "m/s"}}};

const std::array<std::tuple<const char*, const char*, Property_value, const char*>, 4> spatial_states{
    {{"position", "m", Vector3_value{}, "ned"},
     {"velocity", "m/s", Vector3_value{}, "ned"},
     {"attitude", "1", Attitude_value{}, ""},
     {"angular-rate", "rad/s", Vector3_value{}, "body"}}};

// Sets an environment variable, or removes it if the value is empty.
bool set_environment(const char* const name, const char* const value)
{
#ifdef _WIN32
    return _putenv_s(name, value) == 0;
#else
    return ((*value == '\0') ? unsetenv(name) : setenv(name, value, 1)) == 0;
#endif
}

struct Flight_options
{
    std::string aircraft{"c172p"};
    std::int32_t rate_hz{100};
    std::string physics_rate{"100"};
    std::string height_m{"1000"};
    std::array<float64, 4> controls{0.0, 0.0, 0.0, 0.5};
    std::string data_directory{GAF_JSBSIM_DATA_DIRECTORY};
};

// One airplane whose controls are constants.
class Flight
{
public:
    explicit Flight(const Flight_options& setup)
    {
        EXPECT_TRUE(Jsbsim::register_airplane(registry_, setup.data_directory,
                                              [this](const std::string& message) { messages += message + "\n"; })
                        .is_ok());
        Component_description airplane{};
        airplane.id = "airplane";
        airplane.type = "jsbsim.airplane";
        airplane.rate_hz = setup.rate_hz;
        airplane.parameters = {{"aircraft", setup.aircraft, "1", {}}, {"physics-rate", setup.physics_rate, "1", {}},
                               {"height", setup.height_m, "m", {}},   {"airspeed", "55", "m/s", {}},
                               {"heading", "60", "deg", {}},          {"latitude", "45", "deg", {}},
                               {"longitude", "10", "deg", {}}};
        for (std::size_t i{0U}; i < controls.size(); ++i)
        {
            Property_declaration property{};
            property.definition.path = std::string{"/"} + controls.at(i);
            property.definition.default_value = setup.controls.at(i);
            property.definition.access = Access::constant;
            description_.properties.push_back(property);
            airplane.inputs.push_back({controls.at(i), property.definition.path, {}, false, {}});
        }
        for (const auto& [name, unit] : states)
        {
            Property_declaration property{};
            property.definition.path = std::string{"/"} + name;
            property.definition.unit = find_unit(unit).value();
            description_.properties.push_back(property);
            airplane.outputs.push_back({name, property.definition.path, {}, false, {}});
        }
        for (const auto& [name, unit, value, frame] : spatial_states)
        {
            Property_declaration property{};
            property.definition.path = std::string{"/"} + name;
            property.definition.type = type_of(value);
            property.definition.unit = find_unit(unit).value();
            property.definition.default_value = value;
            property.definition.frame = frame;
            description_.properties.push_back(property);
            airplane.outputs.push_back({name, property.definition.path, {}, false, {}});
        }
        description_.components = {airplane};
        description_.base_rate_hz = setup.rate_hz;
    }
    Status configure()
    {
        return system.configure(description_, registry_, report);
    }
    void start()
    {
        ASSERT_TRUE(configure().is_ok()) << messages;
        ASSERT_TRUE(system.initialize().is_ok()) << messages;
        ASSERT_TRUE(system.start().is_ok());
    }
    template <typename T>
    T get(const std::string& state)
    {
        const Property_store& store{*system.properties()};
        return std::get<T>(store.sample(store.find("/" + state).value()).value().value);
    }
    float64 operator[](const std::string& state)
    {
        const Property_store& store{*system.properties()};
        return std::get<float64>(store.sample(store.find("/" + state).value()).value().value);
    }
    std::vector<float64> all()
    {
        std::vector<float64> values{};
        for (const auto& state : states)
        {
            values.push_back((*this)[state.first]);
        }
        return values;
    }

    std::string messages{};
    Configuration_report report{};

private:
    System_description description_{};
    Component_registry registry_{};
    Testing::Fake_time time_{};
    Testing::Fake_stopwatch stopwatch_{};

public:
    System system{Services{time_, stopwatch_}};
};

// Flies for a time and returns one state.
float64 fly(const Flight_options& setup, const std::int64_t ticks, const std::string& state)
{
    Flight flight{setup};
    flight.start();
    EXPECT_TRUE(flight.system.run(ticks).is_ok());
    return flight[state];
}

} // namespace

TEST(Jsbsim, MatchesJsbsimUsedDirectly)
{
    Flight_options setup{};
    setup.controls = {0.05, -0.05, 0.02, 0.8};
    Flight flight{setup};
    flight.start();

    // The same flight through JSBSim's property tree, which the adapter does not use for this.
    JSBSim::FGFDMExec direct{};
    direct.SetDebugLevel(0);
    direct.Setdt(0.01);
    direct.SetRootDir(SGPath{setup.data_directory});
    direct.SetAircraftPath(SGPath{"aircraft"});
    direct.SetEnginePath(SGPath{"engine"});
    direct.SetSystemsPath(SGPath{"systems"});
    ASSERT_TRUE(direct.LoadModel("c172p"));
    direct.DisableOutput();
    direct.SetPropertyValue("ic/lat-geod-deg", 45.0);
    direct.SetPropertyValue("ic/long-gc-deg", 10.0);
    direct.SetPropertyValue("ic/h-sl-ft", 1000.0 / meters_per_foot);
    direct.SetPropertyValue("ic/psi-true-deg", 60.0);
    direct.SetPropertyValue("ic/vt-fps", 55.0 / meters_per_foot);
    ASSERT_TRUE(direct.RunIC());
    direct.SetPropertyValue("propulsion/set-running", -1);
    direct.SetPropertyValue("fcs/aileron-cmd-norm", 0.05);
    direct.SetPropertyValue("fcs/elevator-cmd-norm", -0.05);
    direct.SetPropertyValue("fcs/rudder-cmd-norm", 0.02);
    direct.SetPropertyValue("fcs/throttle-cmd-norm", 0.8);

    const std::vector<std::tuple<const char*, const char*, float64>> pairs{
        {"height", "position/geod-alt-ft", meters_per_foot},
        {"latitude", "position/lat-geod-rad", 1.0},
        {"longitude", "position/long-gc-rad", 1.0},
        {"roll", "attitude/phi-rad", 1.0},
        {"pitch", "attitude/theta-rad", 1.0},
        {"heading", "attitude/psi-rad", 1.0},
        {"roll-rate", "velocities/p-rad_sec", 1.0},
        {"pitch-rate", "velocities/q-rad_sec", 1.0},
        {"yaw-rate", "velocities/r-rad_sec", 1.0},
        {"airspeed", "velocities/vt-fps", meters_per_foot},
        {"climb-rate", "velocities/h-dot-fps", meters_per_foot},
    };
    float64 north_m{0.0};
    float64 east_m{0.0};
    for (std::int32_t tick{0}; tick < 1000; ++tick)
    {
        ASSERT_TRUE(flight.system.step().is_ok());
        ASSERT_TRUE(direct.Run());
        for (const auto& [state, property, scale] : pairs)
        {
            const float64 expected{direct.GetPropertyValue(property) * scale};
            ASSERT_NEAR(flight[state], expected, 1.0e-9 * std::max(1.0, std::abs(expected))) << state << " " << tick;
        }
        north_m += direct.GetPropertyValue("velocities/v-north-fps") * meters_per_foot * 0.01;
        east_m += direct.GetPropertyValue("velocities/v-east-fps") * meters_per_foot * 0.01;
    }
    // The position comes from this project's own geometry, so compare it with the integrated velocity.
    ASSERT_GT(std::hypot(north_m, east_m), 200.0);
    EXPECT_NEAR(flight["north"], north_m, 0.5);
    EXPECT_NEAR(flight["east"], east_m, 0.5);
    EXPECT_NEAR(flight["height"], 1000.0, 300.0);
}

TEST(Jsbsim, StartsAsConfigured)
{
    const Flight_options options{};
    const float64 degree{3.14159265358979323846 / 180.0};
    EXPECT_NEAR(fly(options, 1, "height"), 1000.0, 0.1);
    EXPECT_NEAR(fly(options, 1, "latitude"), 45.0 * degree, 1.0e-6);
    EXPECT_NEAR(fly(options, 1, "longitude"), 10.0 * degree, 1.0e-6);
    EXPECT_NEAR(fly(options, 1, "heading"), 60.0 * degree, 1.0e-3);
    EXPECT_NEAR(fly(options, 1, "airspeed"), 55.0, 0.1);
    EXPECT_NEAR(fly(options, 1, "north"), 0.55 * std::cos(60.0 * degree), 0.01);
    EXPECT_NEAR(fly(options, 1, "east"), 0.55 * std::sin(60.0 * degree), 0.01);
}

TEST(Jsbsim, VectorsAgreeWithSingleNumbers)
{
    Flight_options options{};
    options.controls = {0.1, -0.05, 0.05, 1.0};
    Flight flight{options};
    flight.start();
    Vector3_value previous{};
    for (std::int32_t tick{0}; tick < 1000; ++tick)
    {
        ASSERT_TRUE(flight.system.step().is_ok());
        const auto position = flight.get<Vector3_value>("position");
        const auto velocity = flight.get<Vector3_value>("velocity");
        const auto rate = flight.get<Vector3_value>("angular-rate");
        const auto q = flight.get<Attitude_value>("attitude");
        ASSERT_DOUBLE_EQ(position.x, flight["north"]);
        ASSERT_DOUBLE_EQ(position.y, flight["east"]);
        ASSERT_DOUBLE_EQ(velocity.z, -flight["climb-rate"]);
        ASSERT_EQ(rate, (Vector3_value{flight["roll-rate"], flight["pitch-rate"], flight["yaw-rate"]}));
        // Where the nose points, once from the quaternion and once from the angles.
        const float64 north{1.0 - (2.0 * ((q.y * q.y) + (q.z * q.z)))};
        const float64 east{2.0 * ((q.x * q.y) + (q.w * q.z))};
        const float64 down{2.0 * ((q.x * q.z) - (q.w * q.y))};
        ASSERT_NEAR(north, std::cos(flight["pitch"]) * std::cos(flight["heading"]), 1.0e-12);
        ASSERT_NEAR(east, std::cos(flight["pitch"]) * std::sin(flight["heading"]), 1.0e-12);
        ASSERT_NEAR(down, -std::sin(flight["pitch"]), 1.0e-12);
        if (tick > 0)
        {
            ASSERT_NEAR((position.x - previous.x) / 0.01, velocity.x, 0.2);
            ASSERT_NEAR((position.y - previous.y) / 0.01, velocity.y, 0.2);
            ASSERT_NEAR((position.z - previous.z) / 0.01, velocity.z, 0.2);
        }
        previous = position;
    }
}

TEST(Jsbsim, ControlsActInTheDocumentedDirections)
{
    const auto with = [](const std::size_t control, const float64 value)
    {
        Flight_options setup{};
        setup.controls.at(control) = value;
        return setup;
    };
    const std::int64_t one_second{100};
    EXPECT_GT(fly(with(0U, 0.3), one_second, "roll"), fly(with(0U, -0.3), one_second, "roll") + 0.1);
    EXPECT_LT(fly(with(1U, 0.2), one_second, "pitch"), fly(with(1U, -0.2), one_second, "pitch") - 0.1);
    EXPECT_LT(fly(with(2U, 0.3), one_second, "yaw-rate"), fly(with(2U, -0.3), one_second, "yaw-rate") - 0.05);
    EXPECT_GT(fly(with(3U, 1.0), 2 * one_second, "airspeed"), fly(with(3U, 0.0), 2 * one_second, "airspeed") + 1.0);
}

TEST(Jsbsim, RepeatsExactlyAfterReset)
{
    // JSBSim's own reset does not achieve this for the J3Cub and the sgs126.
    for (const char* const aircraft : {"c172p", "J3Cub", "sgs126"})
    {
        Flight_options setup{};
        setup.aircraft = aircraft;
        Flight flight{setup};
        flight.start();
        ASSERT_TRUE(flight.system.run(2000).is_ok());
        const std::vector<float64> first{flight.all()};
        ASSERT_TRUE(flight.system.pause().is_ok());
        ASSERT_TRUE(flight.system.reset().is_ok());
        ASSERT_TRUE(flight.system.start().is_ok());
        ASSERT_TRUE(flight.system.run(2000).is_ok());
        EXPECT_EQ(flight.all(), first) << aircraft;
    }
}

TEST(Jsbsim, ComponentRateDoesNotChangeThePhysics)
{
    Flight_options slow{};
    slow.rate_hz = 25;
    EXPECT_DOUBLE_EQ(fly(slow, 250, "height"), fly(Flight_options{}, 1000, "height"));
    Flight_options uneven{}; // one tick is not a whole number of nanoseconds
    uneven.rate_hz = 60;
    uneven.physics_rate = "120";
    EXPECT_NEAR(fly(uneven, 600, "height"), fly(Flight_options{}, 1000, "height"), 5.0);
}

TEST(Jsbsim, RateThatDoesNotFitIsAFault)
{
    Flight_options setup{};
    setup.rate_hz = 60;
    Flight flight{setup};
    flight.start();
    EXPECT_EQ(flight.system.step().code(), Status_code::component_fault);
    EXPECT_NE(flight.messages.find("physics-rate"), std::string::npos) << flight.messages;
}

TEST(Jsbsim, ProblemsWithTheAircraftAreFoundAtStartup)
{
    const std::string directory{std::string{GAF_TEST_OUTPUT_DIRECTORY} + "/jsbsim-data"};
    std::filesystem::create_directories(directory + "/aircraft/damaged");
    std::filesystem::create_directories(directory + "/aircraft/empty");
    std::ofstream{directory + "/aircraft/damaged/damaged.xml"} << "<fdm_config><metrics>";
    std::ofstream{directory + "/aircraft/empty/empty.xml"} << "<fdm_config name=\"empty\" version=\"2.0\"/>";
    for (const char* const aircraft : {"no-such-aircraft", "damaged", "empty"})
    {
        Flight_options setup{};
        setup.aircraft = aircraft;
        setup.data_directory = directory;
        Flight flight{setup};
        EXPECT_FALSE(flight.configure().is_ok()) << aircraft;
        EXPECT_FALSE(flight.report.empty()) << aircraft;
        EXPECT_NE(flight.messages.find("JSBSim"), std::string::npos) << aircraft << flight.messages;
    }
    for (const char* const name : {"../c172p", "c172p/c172p", ""})
    {
        Flight_options setup{};
        setup.aircraft = name;
        EXPECT_FALSE(Flight{setup}.configure().is_ok()) << name;
    }
}

TEST(Jsbsim, RandomDispersionIsRefused)
{
    ASSERT_TRUE(set_environment("JSBSIM_DISPERSE", "1"));
    Flight flight{Flight_options{}};
    const Status status{flight.configure()};
    ASSERT_TRUE(set_environment("JSBSIM_DISPERSE", ""));
    EXPECT_FALSE(status.is_ok());
    EXPECT_NE(flight.messages.find("JSBSIM_DISPERSE"), std::string::npos);
}

TEST(Jsbsim, HittingTheGroundIsContained)
{
    Flight_options setup{};
    setup.height_m = "100";
    setup.controls = {0.0, 1.0, 0.0, 1.0}; // straight down
    Flight flight{setup};
    flight.start();
    const Status status{flight.system.run(3000)};
    // JSBSim may bounce the airplane or fail. Either way every published value is sensible.
    for (const float64 value : flight.all())
    {
        EXPECT_TRUE(std::isfinite(value));
    }
    EXPECT_EQ(flight.system.state(), status.is_ok() ? System_state::running : System_state::faulted);
    EXPECT_LT(flight["height"], 100.0);
}

TEST(Jsbsim, ExamplesRepeatExactly)
{
    const auto read = [](const std::string& path)
    {
        std::ostringstream text{};
        text << std::ifstream{path}.rdbuf();
        return text.str();
    };
    for (const std::string name : {"jsbsim-airplane", "jsbsim-glider"})
    {
        const std::string logs{std::string{GAF_TEST_OUTPUT_DIRECTORY} + "/" + name};
        for (const char* const run : {"-1", "-2"})
        {
            std::ostringstream output{};
            ASSERT_EQ(Examples::run({std::string{GAF_CONFIGURATION_DIRECTORY} + "/" + name + ".xml",
                                     GAF_SCHEMA_DIRECTORY, logs + run},
                                    output),
                      Examples::Exit_code::success)
                << output.str();
        }
        const std::string first{read(logs + "-1/properties.csv")};
        EXPECT_GT(first.size(), 100'000U);
        EXPECT_EQ(first, read(logs + "-2/properties.csv"));
    }
}
