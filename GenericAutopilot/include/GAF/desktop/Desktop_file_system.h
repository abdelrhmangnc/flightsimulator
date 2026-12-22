// File access through the operating system.
#ifndef GAF_DESKTOP_DESKTOP_FILE_SYSTEM_H
#define GAF_DESKTOP_DESKTOP_FILE_SYSTEM_H

#include <GAF/hal/File_system.h>

namespace GAF::Desktop
{

class Desktop_file_system final : public HAL::File_system
{
public:
    Result<std::string> read_all(const std::string& path) override;
};

} // namespace GAF::Desktop

#endif
