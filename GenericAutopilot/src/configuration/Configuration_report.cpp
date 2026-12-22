// Text form of configuration issues.
#include <GAF/configuration/Configuration_report.h>

namespace GAF
{

std::string to_text(const Configuration_issue& issue)
{
    std::string text{issue.where.file};
    if (issue.where.line > 0)
    {
        text += ":" + std::to_string(issue.where.line);
    }
    return text + ": " + issue.message;
}

} // namespace GAF
