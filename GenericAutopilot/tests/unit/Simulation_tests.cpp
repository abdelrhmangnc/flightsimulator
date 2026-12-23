#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/desktop/Desktop_services.h>
#include <GAF/simulation/Mock_services.h>
#include <GAF/simulation/Mock_vehicles.h>
#include <GAF/simulation/Replay.h>
#include <GAF/simulation/Simulated_time.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace GAF;
using namespace GAF::Simulation;

namespace
{

// A directory that is removed afterwards.
class Temporary_directory
{
public:
    Temporary_directory()
        : path_{std::string{GAF_TEST_OUTPUT_DIRECTORY} + "/gaf-" +
                testing::UnitTest::GetInstance()->current_test_info()->name()}
    {
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }
    ~Temporary_directory()
    {
        std::error_code ignored{};
        std::filesystem::remove_all(path_, ignored);
    }
    Temporary_directory(const Temporary_directory&) = delete;
    Temporary_directory& operator=(const Temporary_directory&) = delete;
    const std::string& path() const
    {
        return path_;
    }

private:
    std::string path_;
};

} // namespace

TEST(Clocks, SimulatedTimeJumpsAndNeverGoesBack)
{
    Simulated_time time{};
    EXPECT_TRUE(time.wait_until(Time_point::from_ns(5)).is_ok());
    EXPECT_TRUE(time.wait_until(Time_point::from_ns(3)).is_ok());
    EXPECT_EQ(time.now().ns(), 5);
}

TEST(Clocks, SteadyTimeWaitsAtLeastAsLongAsAsked)
{
    Desktop::Steady_time time{};
    const Desktop::Steady_stopwatch stopwatch{};
    const Duration before{stopwatch.elapsed()};
    const Time_point due{Time_point::from_ns(time.now().ns() + 5'000'000)};
    EXPECT_TRUE(time.wait_until(due).is_ok());
    EXPECT_GE(time.now().ns(), due.ns());
    EXPECT_GE(stopwatch.elapsed().ns() - before.ns(), 5'000'000);
    EXPECT_TRUE(time.wait_until(Time_point{}).is_ok()); // in the past: returns at once
}

TEST(LoopbackChannel, KeepsOrderAcrossTheEndOfItsBuffer)
{
    Loopback_channel channel{4U};
    const char data[]{'a', 'b', 'c'};
    char buffer[8]{};
    for (int round{0}; round < 5; ++round)
    {
        EXPECT_TRUE(channel.try_send(Span<const char>{data}).is_ok());
        EXPECT_EQ(channel.try_send(Span<const char>{data}).code(), Status_code::capacity_exceeded);
        EXPECT_EQ(channel.try_receive(Span<char>{buffer}).value(), 3U); // nothing of the refused message
        EXPECT_EQ(std::string(buffer, 3U), "abc");
        EXPECT_EQ(channel.try_receive(Span<char>{buffer}).value(), 0U);
    }
}

TEST(CreateChannels, ReportsUnknownTypes)
{
    Configuration_report report{};
    const HAL::Byte_channels channels{
        create_channels({{"good", "loopback", 8, {}}, {"bad", "serial", 8, {"c.xml", 4}}}, report)};
    EXPECT_EQ(channels.size(), 1U);
    ASSERT_EQ(report.size(), 1U);
    EXPECT_EQ(report[0].where.line, 4);
}

TEST(PersistentStores, StoreAndLoad)
{
    const Temporary_directory directory{};
    Memory_store memory{};
    Desktop::Desktop_persistent_store desktop{directory.path()};
    for (HAL::Persistent_store* const store :
         {static_cast<HAL::Persistent_store*>(&memory), static_cast<HAL::Persistent_store*>(&desktop)})
    {
        const std::string binary{"x\0y", 3U};
        EXPECT_EQ(store->load("run").status().code(), Status_code::not_found);
        EXPECT_TRUE(store->store("run", "old and longer").is_ok());
        EXPECT_TRUE(store->store("run", binary).is_ok());
        EXPECT_EQ(store->load("run").value(), binary);
        for (const char* const key : {"", "../run", "Run", "a/b"})
        {
            EXPECT_EQ(store->store(key, "x").code(), Status_code::invalid_argument) << key;
            EXPECT_EQ(store->load(key).status().code(), Status_code::invalid_argument) << key;
        }
    }
    Desktop::Desktop_persistent_store missing{directory.path() + "/none"};
    EXPECT_EQ(missing.store("run", "x").code(), Status_code::io_error);
}

TEST(OutputDirectory, CreatesReplacesAndReportsFailure)
{
    const Temporary_directory directory{};
    Desktop::Desktop_output_directory output{directory.path() + "/new/logs"};
    for (const char* const text : {"first version", "second"})
    {
        const auto file = output.create("a.txt");
        ASSERT_TRUE(file.is_ok());
        EXPECT_TRUE(file.value()->write(text).is_ok());
        EXPECT_TRUE(file.value()->flush().is_ok());
    }
    EXPECT_EQ(std::filesystem::file_size(directory.path() + "/new/logs/a.txt"), 6U);
    // A file where the directory should be. (Permissions would not stop a test run as root.)
    Desktop::Desktop_output_directory blocked{directory.path() + "/new/logs/a.txt"};
    EXPECT_EQ(blocked.create("b.txt").status().code(), Status_code::io_error);
}

TEST(DescribedActuators, PresentsMetadata)
{
    Vehicle_description vehicle{};
    for (const char* const id : {"left", "right"})
    {
        vehicle.actuators.push_back({id, "mock.motor", {{"torque", Units::one, -1.0, 1.0}}, {}});
    }
    const Described_actuators actuators{vehicle};
    ASSERT_EQ(actuators.actuators().size(), 2U);
    EXPECT_EQ(actuators.actuators()[0U].name, "left.torque");
    EXPECT_EQ(actuators.actuators()[1U].name, "right.torque");
}

TEST(MockVehicles, RegisterDissimilarContracts)
{
    Component_registry registry{};
    ASSERT_TRUE(register_mock_vehicles(registry).is_ok());
    EXPECT_EQ(registry.catalog().find("mock.rover")->inputs.size(), 2U);
    EXPECT_EQ(registry.catalog().find("mock.multirotor")->inputs.size(), 3U);
    EXPECT_EQ(registry.catalog().find("mock.boat")->parameters.size(), 4U);
    // The controller of each vehicle reads its states and writes its demands.
    for (const std::string name : {"mock.rover", "mock.multirotor", "mock.boat", "mock.helicopter"})
    {
        const Component_descriptor& vehicle{*registry.catalog().find(name)};
        const Component_descriptor& controller{*registry.catalog().find(name + "-controller")};
        EXPECT_EQ(controller.inputs.size(), vehicle.outputs.size());
        EXPECT_EQ(controller.outputs.size(), vehicle.inputs.size());
    }
    EXPECT_EQ(register_mock_vehicles(registry).code(), Status_code::already_exists);
}

TEST(Hosts, RejectFactoriesThatReturnNothing)
{
    Component_registry registry{};
    EXPECT_EQ(register_vehicle(registry, "a", {}).code(), Status_code::invalid_argument);
    EXPECT_EQ(register_controller(registry, "a", [] { return nullptr; }).code(), Status_code::invalid_argument);
    EXPECT_EQ(register_sensor(registry, "a", [] { return nullptr; }).code(), Status_code::invalid_argument);
}

namespace
{

const std::string header{"time-ns,property,type,unit,value,quality\n"};

struct Mistake
{
    const char* name;
    std::string rows;
    std::int64_t line;
};

class Recording_mistake : public testing::TestWithParam<Mistake>
{
};

} // namespace

TEST_P(Recording_mistake, IsReportedWithItsLine)
{
    Configuration_report report{};
    EXPECT_FALSE(parse_recording(GetParam().rows, "r.csv", report).is_ok());
    ASSERT_EQ(report.size(), 1U);
    EXPECT_EQ(report[0].where.line, GetParam().line) << report[0].message;
}

INSTANTIATE_TEST_SUITE_P(
    All,
    Recording_mistake,
    testing::Values(Mistake{"Empty", "", 1},
                    Mistake{"WrongHeader", "time,value\n", 1},
                    Mistake{"NoData", header + "0,/a,int32,1,5,valid\n", 2},
                    Mistake{"BadTime", header + "x,/a,float64,1,5,valid\n", 2},
                    Mistake{"BadValue", header + "0,/a,float64,1,5,valid\n1,/a,float64,1,nan,valid\n", 3},
                    Mistake{"BadPath", header + "0,a,float64,1,5,valid\n", 2},
                    Mistake{"BadUnit", header + "0,/a,float64,parsec,5,valid\n", 2},
                    Mistake{"NotSI", header + "0,/a,float64,deg,5,valid\n", 2},
                    Mistake{"BadQuality", header + "0,/a,float64,1,5,good\n", 2},
                    Mistake{"CutShort", header + "0,/a,float64,1,5,valid\n1,/a,float64,1,\n", 3},
                    Mistake{"TimeGoesBack", header + "5,/a,float64,1,5,valid\n4,/a,float64,1,5,valid\n", 3},
                    Mistake{"TypeChanges", header + "0,/a,float64,1,5,valid\n1,/a,vector3,1,5 5 5,valid\n", 3},
                    Mistake{"ShortVector", header + "0,/a,vector3,1,5 5,valid\n", 2},
                    Mistake{"NotAUnitQuaternion", header + "0,/a,attitude,1,0 0 0 0,valid\n", 2},
                    Mistake{"UnitChanges", header + "0,/a,float64,1,5,valid\n1,/a,float64,m,5,valid\n", 3},
                    Mistake{"SameName", header + "0,/a/b,float64,1,5,valid\n1,/a-b,float64,1,5,valid\n", 3}),
    [](const testing::TestParamInfo<Mistake>& mistake) { return mistake.param.name; });

TEST(Replay, SurvivesDamageAtEveryByte)
{
    const std::string valid{header + "10,/a/b,float64,m,1.5,valid\n11,/note,text,1,\"x,y\",valid\n"};
    const std::string damage{",\"\n9\0\xFF", 6U};
    const auto expect_reason = [](const std::string& text, const std::size_t position)
    {
        Configuration_report report{};
        const bool is_ok{parse_recording(text, "r.csv", report).is_ok()};
        EXPECT_EQ(is_ok, report.empty()) << position;
    };
    for (std::size_t i{0U}; i < valid.size(); ++i)
    {
        expect_reason(valid.substr(0U, i), i);
        for (const char byte : damage)
        {
            std::string changed{valid};
            changed[i] = byte;
            expect_reason(changed, i);
        }
    }
}

TEST(Replay, KeepsVectorsAndAttitudesTogether)
{
    Configuration_report report{};
    Result<std::vector<Recorded_channel>> recording{
        parse_recording(header + "10,/v,vector3,m,1 2 3,valid\n10,/q,attitude,1,1 0 0 0,valid\n"
                                 "20,/v,vector3,m,4 5 6,valid\n20,/s,float64,m,7,valid\n",
                        "r.csv", report)};
    ASSERT_TRUE(recording.is_ok());
    Replay_sensor sensor{std::make_shared<const std::vector<Recorded_channel>>(recording.value())};
    ASSERT_EQ(HAL::element_count(sensor.channels()), 8U);
    EXPECT_EQ(sensor.channels()[1U].type, Property_type::attitude);
    Sample<float64> samples[8]{};
    const auto expect = [&](const std::int64_t now, const std::vector<float64>& values)
    {
        ASSERT_TRUE(sensor.poll(Time_point::from_ns(now), Span<Sample<float64>>{samples}).is_ok());
        for (std::size_t i{0U}; i < values.size(); ++i)
        {
            EXPECT_DOUBLE_EQ(samples[i].value, values[i]) << now << " " << i;
        }
    };
    expect(15, {1.0, 2.0, 3.0, 1.0, 0.0, 0.0, 0.0});
    EXPECT_EQ(samples[7].quality, Quality::never_written);
    expect(25, {4.0, 5.0, 6.0, 1.0, 0.0, 0.0, 0.0, 7.0});
    EXPECT_EQ(samples[3].time.ns(), 10);
    EXPECT_EQ(samples[7].quality, Quality::valid);
}

TEST(Replay, FollowsTheRecording)
{
    Configuration_report report{};
    Result<std::vector<Recorded_channel>> recording{
        parse_recording(header + "10,/a/b,float64,m,1,valid\n10,/note,text,1,\"x,y\",valid\n"
                                 "20,/a/b,float64,m,2,invalid\n30,/a/b,float64,m,3,valid\n",
                        "r.csv", report)};
    ASSERT_TRUE(recording.is_ok());
    Replay_sensor sensor{std::make_shared<const std::vector<Recorded_channel>>(recording.value())};
    ASSERT_EQ(sensor.channels().size(), 1U);
    EXPECT_EQ(sensor.channels()[0U].name, "a-b");
    Sample<float64> samples[1]{};
    const auto poll = [&](const std::int64_t now)
    {
        EXPECT_TRUE(sensor.poll(Time_point::from_ns(now), Span<Sample<float64>>{samples}).is_ok());
        return samples[0];
    };
    for (int run{0}; run < 2; ++run)
    {
        EXPECT_EQ(poll(9).quality, Quality::never_written);
        EXPECT_DOUBLE_EQ(poll(15).value, 1.0);
        EXPECT_EQ(poll(15).time.ns(), 10); // when it was acquired, not when it was read
        EXPECT_EQ(poll(20).quality, Quality::invalid);
        EXPECT_DOUBLE_EQ(poll(1000).value, 3.0);
        EXPECT_EQ(poll(1000).time.ns(), 30);
        ASSERT_TRUE(sensor.reset().is_ok());
    }
}
