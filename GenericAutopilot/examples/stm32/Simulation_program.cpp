// Runs a simulated system on a microcontroller. It drives no hardware except the serial port.
//
// Rows of properties.csv are sent as they are. Every other line starts with "# ", so that a capture of the serial
// port is itself a properties.csv that tools/plot_run.py can draw.
#include <Board.h>

#include <GAF/core/Assertion.h>
#include <GAF/runtime/System.h>
#include <GAF/simulation/Hold_controllers.h>
#include <GAF/simulation/Mock_vehicles.h>
#include <GAF/simulation/Simulated_time.h>

#include <cstdlib>
#include <exception>
#include <new>

namespace GAF::Examples
{

System_description system_configuration(); // in System_configuration.cpp, which gaf_run writes

namespace
{

void send(const std::string_view text) noexcept
{
    gaf_board_write(text.data(), text.size());
}

Time_point board_time() noexcept
{
    return Time_point::from_ns(static_cast<std::int64_t>(gaf_board_microseconds()) * 1000);
}

class Board_time final : public HAL::Time_service
{
public:
    Time_point now() const noexcept override
    {
        return board_time();
    }
    Status wait_until(const Time_point time) noexcept override
    {
        while (board_time().ns() < time.ns())
        {
            // Nothing else runs on the chip.
        }
        return Status{};
    }
};

class Board_stopwatch final : public HAL::Stopwatch
{
public:
    Duration elapsed() const noexcept override
    {
        return board_time() - Time_point{};
    }
};

class Serial_file final : public HAL::Output_file
{
public:
    explicit Serial_file(const bool is_marked) : is_marked_{is_marked}
    {
    }

    Status write(std::string_view text) noexcept override
    {
        while (!text.empty())
        {
            if (is_marked_ && is_line_start_)
            {
                send("# ");
            }
            const std::size_t end{text.find('\n')};
            const std::size_t length{(end == std::string_view::npos) ? text.size() : (end + 1U)};
            send(text.substr(0U, length));
            is_line_start_ = (end != std::string_view::npos);
            text.remove_prefix(length);
        }
        return Status{};
    }
    Status flush() noexcept override
    {
        return Status{};
    }

private:
    bool is_marked_;
    bool is_line_start_{true};
};

class Serial_directory final : public HAL::Output_directory
{
public:
    Result<std::unique_ptr<HAL::Output_file>> create(const std::string& name) override
    {
        send("# file: ");
        send(name);
        send("\n");
        return Result<std::unique_ptr<HAL::Output_file>>{std::make_unique<Serial_file>(name != "properties.csv")};
    }
};

[[noreturn]] void stop(const std::string_view reason) noexcept
{
    send("\n# stopped: ");
    send(reason);
    send("\n");
    std::abort();
}

Status run(const System_description& description, Configuration_report& report)
{
    Component_registry registry{};
    Status status{Simulation::register_mock_vehicles(registry)};
    status = status.is_ok() ? Simulation::register_hold_controllers(registry) : status;
    if (!status.is_ok())
    {
        return status;
    }
    Simulation::Simulated_time simulated_time{};
    Board_time real_time{};
    HAL::Time_service& time{(description.simulation.clock == Clock_mode::simulated)
                                ? static_cast<HAL::Time_service&>(simulated_time)
                                : static_cast<HAL::Time_service&>(real_time)};
    Board_stopwatch stopwatch{};
    Serial_directory output{};
    System system{Services{time, stopwatch, &output}};
    status = system.configure(description, registry, report);
    status = status.is_ok() ? system.initialize() : status;
    status = status.is_ok() ? system.start() : status;
    // A configuration without a duration runs until the chip is reset.
    const bool is_endless{status.is_ok() && (system.configured_ticks() == 0)};
    status = status.is_ok() ? system.run(system.configured_ticks()) : status;
    while (is_endless && status.is_ok())
    {
        status = system.step();
    }
    return status;
}

} // namespace
} // namespace GAF::Examples

void GAF::assertion_failed(const char* const condition, const char* const file, const std::int32_t line) noexcept
{
    GAF::Examples::send("\n# ");
    GAF::Examples::send(file);
    GAF::Examples::send(":");
    GAF::Examples::send(std::to_string(line));
    GAF::Examples::send(": assertion failed: ");
    GAF::Examples::stop(condition);
}

bool GAF::assertions_enabled() noexcept
{
    return true;
}

extern "C" std::int32_t gaf_run_simulation()
{
    using GAF::Examples::send;
    static_cast<void>(std::set_new_handler([] { GAF::Examples::stop("out of memory"); }));
    static_cast<void>(std::set_terminate([] { GAF::Examples::stop("std::terminate was called"); }));
    const GAF::System_description description{GAF::Examples::system_configuration()};
    send("# system: ");
    send(description.name);
    send("\n");
    GAF::Configuration_report report{};
    const GAF::Status status{GAF::Examples::run(description, report)};
    for (const GAF::Configuration_issue& issue : report)
    {
        send("# problem: ");
        send(issue.message);
        send("\n");
    }
    send("# finished: ");
    send(GAF::to_text(status.code()));
    send("\n");
    return status.is_ok() ? 0 : 1;
}
