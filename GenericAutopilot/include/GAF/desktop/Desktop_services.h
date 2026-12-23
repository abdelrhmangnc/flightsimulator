// Clocks and storage through the operating system.
#ifndef GAF_DESKTOP_DESKTOP_SERVICES_H
#define GAF_DESKTOP_DESKTOP_SERVICES_H

#include <GAF/hal/Output_directory.h>
#include <GAF/hal/Persistent_store.h>
#include <GAF/hal/Time_service.h>

namespace GAF::Desktop
{

// Real elapsed time. Unaffected by changes to the computer's clock.
class Steady_time final : public HAL::Time_service
{
public:
    Time_point now() const noexcept override;
    Status wait_until(Time_point time) noexcept override;
};

class Steady_stopwatch final : public HAL::Stopwatch
{
public:
    Duration elapsed() const noexcept override;
};

// Files in one directory, which is created when the first file is.
class Desktop_output_directory final : public HAL::Output_directory
{
public:
    explicit Desktop_output_directory(std::string path);
    Result<std::unique_ptr<HAL::Output_file>> create(const std::string& name) override;

private:
    std::string path_;
};

// One file per key in an existing directory.
class Desktop_persistent_store final : public HAL::Persistent_store
{
public:
    explicit Desktop_persistent_store(std::string directory);
    Result<std::string> load(const std::string& key) override;
    Status store(const std::string& key, std::string_view data) override;

private:
    std::string directory_;
};

} // namespace GAF::Desktop

#endif
