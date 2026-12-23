// Runs the example configurations as a user would, and checks the files they write.
#include <Demo_application.h>

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using GAF::Examples::Exit_code;

namespace
{

const std::string configurations{GAF_CONFIGURATION_DIRECTORY};

std::string read(const std::string& path)
{
    std::ifstream stream{path, std::ios::binary};
    EXPECT_TRUE(stream.is_open()) << path;
    std::ostringstream content{};
    content << stream.rdbuf();
    return content.str();
}

class Application_test : public testing::Test
{
protected:
    Application_test()
        : directory{std::string{GAF_TEST_OUTPUT_DIRECTORY} + "/gaf-application-" +
                    testing::UnitTest::GetInstance()->current_test_info()->name()}
    {
        std::filesystem::remove_all(directory);
        std::filesystem::create_directories(directory);
    }
    ~Application_test() override
    {
        std::error_code ignored{};
        std::filesystem::remove_all(directory, ignored);
    }
    Application_test(const Application_test&) = delete;
    Application_test& operator=(const Application_test&) = delete;

    Exit_code run(const std::string& file, const std::string& logs)
    {
        output.str("");
        return GAF::Examples::run({file, GAF_SCHEMA_DIRECTORY, directory + "/" + logs}, output);
    }
    std::string log(const std::string& logs, const std::string& file) const
    {
        return read(directory + "/" + logs + "/" + file);
    }
    // Copies the example configurations so that a test can change them.
    std::string copy_of_configurations() const
    {
        const std::string copy{directory + "/configurations"};
        std::filesystem::copy(configurations, copy, std::filesystem::copy_options::recursive);
        return copy;
    }
    static void replace(const std::string& path, const std::string& from, const std::string& to)
    {
        std::string text{read(path)};
        const std::size_t position{text.find(from)};
        ASSERT_NE(position, std::string::npos) << from;
        text.replace(position, from.size(), to);
        std::ofstream{path, std::ios::binary} << text;
    }

    std::string directory;
    std::ostringstream output{};
};

// Value of the last row for a property.
std::string last_value(const std::string& csv, const std::string& property)
{
    std::istringstream rows{csv};
    std::string result{"none"};
    for (std::string row{}; std::getline(rows, row);)
    {
        if (row.find("," + property + ",") != std::string::npos)
        {
            std::istringstream fields{row};
            for (int i{0}; i < 5; ++i)
            {
                std::getline(fields, result, ',');
            }
        }
    }
    return result;
}

} // namespace

TEST_F(Application_test, SimulatedRunsAreByteIdentical)
{
    for (const std::string name :
         {"signals", "rover", "multirotor", "boat", "helicopter", "helicopter-hold", "replay", "tutorial", "attitude"})
    {
        const std::string file{configurations + "/" + name + ".xml"};
        ASSERT_EQ(run(file, name + "-1"), Exit_code::success) << output.str();
        ASSERT_EQ(run(file, name + "-2"), Exit_code::success) << output.str();
        for (const char* const written : {"properties.csv", "events.csv", "report.txt", "configuration.txt"})
        {
            const std::string first{log(name + "-1", written)};
            EXPECT_GT(first.size(), 100U) << name << " " << written;
            EXPECT_EQ(first, log(name + "-2", written)) << name << " " << written;
        }
    }
}

TEST_F(Application_test, SignalsDemoShowsTheFaultAndTheMessage)
{
    ASSERT_EQ(run(configurations + "/signals.xml", "s"), Exit_code::success);
    const std::string events{log("s", "events.csv")};
    // The last value is from 1.99 s, and the filter runs every 20 ms and accepts 50 ms.
    EXPECT_NE(events.find("2060000000,warning,input became stale,filter,/signal/received"), std::string::npos);
    EXPECT_NE(events.find("3000000000,info,input recovered,filter,/signal/received"), std::string::npos);
    EXPECT_EQ(last_value(log("s", "properties.csv"), "/message/received"), "50"); // 10 Hz for 5 s
}

TEST_F(Application_test, VehiclesMove)
{
    ASSERT_EQ(run(configurations + "/rover.xml", "r"), Exit_code::success);
    EXPECT_NE(last_value(log("r", "properties.csv"), "/true/east"), "0");
    ASSERT_EQ(run(configurations + "/multirotor.xml", "m"), Exit_code::success);
    EXPECT_NE(last_value(log("m", "properties.csv"), "/true/north"), "0");
    ASSERT_EQ(run(configurations + "/helicopter.xml", "h"), Exit_code::success);
    EXPECT_NE(last_value(log("h", "properties.csv"), "/true/height"), "0");
    ASSERT_EQ(run(configurations + "/boat.xml", "b"), Exit_code::success);
    EXPECT_NE(last_value(log("b", "properties.csv"), "/true/east"), "0");
}

TEST_F(Application_test, ControllerStopsWhenTheReplayEnds)
{
    ASSERT_EQ(run(configurations + "/replay.xml", "r"), Exit_code::success);
    const std::string properties{log("r", "properties.csv")};
    EXPECT_EQ(last_value(properties, "/demand/speed"), "0");
    EXPECT_NE(properties.find("9000000000,/demand/speed"), std::string::npos);
    EXPECT_NE(log("r", "events.csv").find("10300000000,warning,input became stale,controller,/measured/speed"),
              std::string::npos);
}

TEST_F(Application_test, RealTimeRunTakesRealTime)
{
    const std::string copy{copy_of_configurations()};
    replace(copy + "/shared/real-time.xml", "2000", "300");
    const auto before = std::chrono::steady_clock::now();
    ASSERT_EQ(run(copy + "/signals-real-time.xml", "s"), Exit_code::success) << output.str();
    // The last of 30 ticks starts at 290 ms.
    EXPECT_GE(std::chrono::steady_clock::now() - before, std::chrono::milliseconds{290});
}

TEST_F(Application_test, SnapshotRecordsInputsAndDefaults)
{
    ASSERT_EQ(run(configurations + "/replay.xml", "r"), Exit_code::success);
    const std::string snapshot{log("r", "configuration.txt")};
    EXPECT_NE(snapshot.find("replay/drive.csv bytes "), std::string::npos);
    EXPECT_NE(snapshot.find("  parameter amplitude 0.5 1\n"), std::string::npos); // default, not in the file
}

TEST_F(Application_test, FatalFaultIsReported)
{
    const std::string copy{copy_of_configurations()};
    replace(copy + "/signals/components.xml", "\"silence\"", "\"error\"");
    EXPECT_EQ(run(copy + "/signals.xml", "s"), Exit_code::run_failed);
    EXPECT_NE(output.str().find("stopped early (component fault), system faulted"), std::string::npos) << output.str();
    EXPECT_NE(log("s", "events.csv").find("2000000000,fatal,shutdown requested,interruption"), std::string::npos);
    EXPECT_NE(log("s", "report.txt").find("ticks completed: 200\n"), std::string::npos);
}

TEST_F(Application_test, RejectedNumberDoesNotStopTheRun)
{
    const std::string copy{copy_of_configurations()};
    replace(copy + "/signals/components.xml", "\"silence\"", "\"not-a-number\"");
    EXPECT_EQ(run(copy + "/signals.xml", "s"), Exit_code::success);
    EXPECT_NE(log("s", "report.txt").find("write rejected: 100\n"), std::string::npos); // 100 Hz for 1 s
    EXPECT_NE(log("s", "events.csv").find("2000000000,warning,input became invalid,filter"), std::string::npos);
}

TEST_F(Application_test, InvalidConfigurationWritesNoLogs)
{
    const std::string copy{copy_of_configurations()};
    replace(copy + "/rover/components.xml", "mock.rover-sensor", "mock.multirotor-sensor");
    EXPECT_EQ(run(copy + "/rover.xml", "r"), Exit_code::invalid_configuration);
    EXPECT_NE(output.str().find("rover/components.xml:"), std::string::npos) << output.str();
    EXPECT_FALSE(std::filesystem::exists(directory + "/r"));
    EXPECT_EQ(run(copy + "/none.xml", "r"), Exit_code::invalid_configuration);
    replace(copy + "/replay/simulation.xml", "drive.csv", "gone.csv");
    EXPECT_EQ(run(copy + "/replay.xml", "r"), Exit_code::invalid_configuration);
    replace(copy + "/signals/communication.xml", "loopback", "serial");
    EXPECT_EQ(run(copy + "/signals.xml", "r"), Exit_code::invalid_configuration);
}

TEST_F(Application_test, MixedUpFramesAreReportedWithTheirLine)
{
    const std::string copy{copy_of_configurations()};
    // The arm is given in north-east-down coordinates, but the component expects body coordinates.
    replace(copy + "/attitude/properties.xml", "access=\"constant\" frame=\"body\"",
            "access=\"constant\" frame=\"ned\"");
    EXPECT_EQ(run(copy + "/attitude.xml", "a"), Exit_code::invalid_configuration);
    EXPECT_NE(output.str().find("attitude/components.xml:11: component 'arm': input 'body' has coordinate frame "
                                "'body' but property '/arm/body' has frame 'ned'"),
              std::string::npos)
        << output.str();
    replace(copy + "/attitude/properties.xml", " access=\"constant\" frame=\"ned\"", " access=\"constant\"");
    EXPECT_EQ(run(copy + "/attitude.xml", "a"), Exit_code::invalid_configuration);
    EXPECT_NE(output.str().find("does not state its frame"), std::string::npos) << output.str();
}

TEST_F(Application_test, EndlessRunIsRefused)
{
    const std::string copy{copy_of_configurations()};
    replace(copy + "/shared/simulated.xml", " duration-ms=\"5000\"", "");
    EXPECT_EQ(run(copy + "/signals.xml", "s"), Exit_code::invalid_configuration);
    EXPECT_NE(output.str().find("duration-ms"), std::string::npos) << output.str();
}

TEST_F(Application_test, FullDiskIsReported)
{
    if (!std::filesystem::exists("/dev/full"))
    {
        GTEST_SKIP() << "needs /dev/full, which refuses every write";
    }
    std::filesystem::create_directories(directory + "/s");
    std::filesystem::create_symlink("/dev/full", directory + "/s/properties.csv");
    EXPECT_EQ(run(configurations + "/signals.xml", "s"), Exit_code::run_failed);
    EXPECT_NE(output.str().find("logs are incomplete"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Ticks completed: 500 of 500"), std::string::npos) << output.str();
}

TEST_F(Application_test, UnusableLogDirectoryIsReported)
{
    std::ofstream{directory + "/blocked"} << "a file, not a directory";
    EXPECT_EQ(run(configurations + "/signals.xml", "blocked"), Exit_code::invalid_configuration);
    EXPECT_NE(output.str().find("cannot create the log files"), std::string::npos) << output.str();
}
