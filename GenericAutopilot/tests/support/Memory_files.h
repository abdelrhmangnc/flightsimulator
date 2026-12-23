// Output files kept in memory, with failures on request.
#ifndef GAF_TESTS_MEMORY_FILES_H
#define GAF_TESTS_MEMORY_FILES_H

#include <GAF/hal/Output_directory.h>

#include <map>

namespace GAF::Testing
{

class Memory_directory final : public HAL::Output_directory
{
public:
    Result<std::unique_ptr<HAL::Output_file>> create(const std::string& name) override
    {
        using File = Result<std::unique_ptr<HAL::Output_file>>;
        if (name == fail_to_create)
        {
            return File{Status_code::io_error};
        }
        std::string& content{files[name]};
        content.clear();
        content.reserve(reserved_bytes);
        return File{std::make_unique<Memory_file>(*this, content)};
    }

    std::map<std::string, std::string> files{};
    std::string fail_to_create{};
    std::int64_t writes_until_failure{-1}; // negative means never
    std::size_t reserved_bytes{0U};

private:
    class Memory_file final : public HAL::Output_file
    {
    public:
        Memory_file(Memory_directory& directory, std::string& content) : directory_{directory}, content_{content}
        {
        }
        Status write(const std::string_view text) noexcept override
        {
            if (directory_.writes_until_failure == 0)
            {
                return Status{Status_code::io_error};
            }
            if (directory_.writes_until_failure > 0)
            {
                --directory_.writes_until_failure;
            }
            content_.append(text);
            return Status{};
        }
        Status flush() noexcept override
        {
            return Status{};
        }

    private:
        Memory_directory& directory_;
        std::string& content_;
    };
};

} // namespace GAF::Testing

#endif
