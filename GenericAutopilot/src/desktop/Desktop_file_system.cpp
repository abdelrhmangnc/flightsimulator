// File access through the C++ standard library.
#include <GAF/desktop/Desktop_file_system.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace GAF::Desktop
{

Result<std::string> Desktop_file_system::read_all(const std::string& path)
{
    std::error_code error{};
    if (!std::filesystem::is_regular_file(path, error))
    {
        return Result<std::string>{Status_code::not_found};
    }
    const std::uintmax_t size{std::filesystem::file_size(path, error)};
    std::ifstream stream{path, std::ios::binary};
    if (error || !stream.is_open())
    {
        return Result<std::string>{Status_code::io_error};
    }
    std::string content(static_cast<std::size_t>(size), '\0');
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));
    if (static_cast<std::uintmax_t>(stream.gcount()) != size)
    {
        return Result<std::string>{Status_code::io_error};
    }
    return Result<std::string>{std::move(content)};
}

} // namespace GAF::Desktop
