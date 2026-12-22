// Problems found in configuration files. Every problem is collected, not only the first.
#ifndef GAF_CONFIGURATION_CONFIGURATION_REPORT_H
#define GAF_CONFIGURATION_CONFIGURATION_REPORT_H

#include <GAF/core/Status.h>

#include <cstdint>
#include <string>
#include <vector>

namespace GAF
{

struct Source_location
{
    std::string file{};
    std::int64_t line{0}; // 0 when no single line applies
};

struct Configuration_issue
{
    Status_code code{Status_code::invalid_configuration};
    Source_location where{};
    std::string message{};
};

using Configuration_report = std::vector<Configuration_issue>;

// "file:line: message", the form most editors recognize.
std::string to_text(const Configuration_issue& issue);

} // namespace GAF

#endif
