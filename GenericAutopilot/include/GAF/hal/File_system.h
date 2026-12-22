// Read access to files. Startup only.
#ifndef GAF_HAL_FILE_SYSTEM_H
#define GAF_HAL_FILE_SYSTEM_H

#include <GAF/core/Result.h>

#include <string>

namespace GAF::HAL
{

class File_system
{
public:
    virtual ~File_system() = default;
    File_system(const File_system&) = delete;
    File_system& operator=(const File_system&) = delete;

    // Whole content of a file. Fails with not_found or io_error.
    virtual Result<std::string> read_all(const std::string& path) = 0;

protected:
    File_system() = default;
};

} // namespace GAF::HAL

#endif
