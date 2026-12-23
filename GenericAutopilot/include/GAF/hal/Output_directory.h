// Writing result files, such as logs.
#ifndef GAF_HAL_OUTPUT_DIRECTORY_H
#define GAF_HAL_OUTPUT_DIRECTORY_H

#include <GAF/core/Result.h>

#include <memory>
#include <string>
#include <string_view>

namespace GAF::HAL
{

class Output_file
{
public:
    virtual ~Output_file() = default;
    Output_file(const Output_file&) = delete;
    Output_file& operator=(const Output_file&) = delete;

    // Appends. Must not allocate, but may block on the storage device.
    virtual Status write(std::string_view text) noexcept = 0;
    virtual Status flush() noexcept = 0;

protected:
    Output_file() = default;
};

class Output_directory
{
public:
    virtual ~Output_directory() = default;
    Output_directory(const Output_directory&) = delete;
    Output_directory& operator=(const Output_directory&) = delete;

    // Creates a file, replacing one with the same name. Startup and shutdown only.
    virtual Result<std::unique_ptr<Output_file>> create(const std::string& name) = 0;

protected:
    Output_directory() = default;
};

} // namespace GAF::HAL

#endif
