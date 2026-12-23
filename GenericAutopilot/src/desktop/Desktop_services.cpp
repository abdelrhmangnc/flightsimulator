// Operating system services.
#include <GAF/desktop/Desktop_file_system.h>
#include <GAF/desktop/Desktop_services.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <thread>
#include <utility>

namespace GAF::Desktop
{
namespace
{

using Clock = std::chrono::steady_clock;

std::int64_t clock_ns() noexcept
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
}

class Desktop_output_file final : public HAL::Output_file
{
public:
    explicit Desktop_output_file(const std::string& path) : stream_{path, std::ios::binary | std::ios::trunc}
    {
    }
    bool is_open() const noexcept
    {
        return stream_.is_open();
    }
    Status write(const std::string_view text) noexcept override
    {
        stream_.write(text.data(), static_cast<std::streamsize>(text.size()));
        return stream_.good() ? Status{} : Status{Status_code::io_error};
    }
    Status flush() noexcept override
    {
        stream_.flush();
        return stream_.good() ? Status{} : Status{Status_code::io_error};
    }

private:
    std::ofstream stream_;
};

} // namespace

Time_point Steady_time::now() const noexcept
{
    return Time_point::from_ns(clock_ns());
}

Status Steady_time::wait_until(const Time_point time) noexcept
{
    std::this_thread::sleep_until(Clock::time_point{std::chrono::nanoseconds{time.ns()}});
    return Status{};
}

Duration Steady_stopwatch::elapsed() const noexcept
{
    return Duration::from_ns(clock_ns());
}

Desktop_output_directory::Desktop_output_directory(std::string path) : path_{std::move(path)}
{
}

Result<std::unique_ptr<HAL::Output_file>> Desktop_output_directory::create(const std::string& name)
{
    using File = Result<std::unique_ptr<HAL::Output_file>>;
    std::error_code error{};
    std::filesystem::create_directories(path_, error); // no error if it exists
    if (error)
    {
        return File{Status_code::io_error};
    }
    auto file = std::make_unique<Desktop_output_file>(path_ + "/" + name);
    return file->is_open() ? File{std::move(file)} : File{Status_code::io_error};
}

Desktop_persistent_store::Desktop_persistent_store(std::string directory) : directory_{std::move(directory)}
{
}

Result<std::string> Desktop_persistent_store::load(const std::string& key)
{
    return HAL::is_valid_key(key) ? Desktop_file_system{}.read_all(directory_ + "/" + key + ".dat")
                                  : Result<std::string>{Status_code::invalid_argument};
}

Status Desktop_persistent_store::store(const std::string& key, const std::string_view data)
{
    if (!HAL::is_valid_key(key))
    {
        return Status{Status_code::invalid_argument};
    }
    // Write a new file and rename it over the old one, so that a failure leaves the old one intact.
    const std::string path{directory_ + "/" + key + ".dat"};
    const std::string temporary_path{path + ".new"};
    bool is_written{false};
    {
        Desktop_output_file file{temporary_path};
        const Status written{file.write(data)};
        const Status flushed{file.flush()};
        is_written = written.is_ok() && flushed.is_ok();
    }
    std::error_code error{};
    if (is_written)
    {
        std::filesystem::rename(temporary_path, path, error);
    }
    return (is_written && !error) ? Status{} : Status{Status_code::io_error};
}

} // namespace GAF::Desktop
