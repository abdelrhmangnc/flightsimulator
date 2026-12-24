// Assembles and runs any system built from the demo and mock components.
#ifndef GAF_EXAMPLES_DEMO_APPLICATION_H
#define GAF_EXAMPLES_DEMO_APPLICATION_H

#include <ostream>
#include <string>

namespace GAF::Examples
{

struct Options
{
    std::string configuration_file{};
    std::string schema_directory{};
    std::string output_directory{}; // empty means the one named in the configuration
};

enum class Exit_code
{
    success = 0,
    wrong_usage = 1,
    invalid_configuration = 2,
    run_failed = 3
};

// This is the only code that names concrete components, vehicles, and platform services.
Exit_code run(const Options& options, std::ostream& output);

// Checks a configuration like run(), then writes it as C++ for a device that cannot read XML files.
Exit_code export_cpp(const Options& options, std::ostream& output);

// Writes the contract of every component type as Markdown. docs/component-reference.md is this text.
Exit_code list_components(std::ostream& output);

} // namespace GAF::Examples

#endif
