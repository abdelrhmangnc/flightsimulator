// Command line of the demo program.
#include <Demo_application.h>

#include <iostream>
#include <vector>

int main(int argc, char** argv)
{
    using GAF::Examples::Exit_code;
    const std::vector<std::string> arguments(argv + 1, argv + argc);
    GAF::Examples::Options options{};
    options.schema_directory = GAF_SCHEMA_DIRECTORY;
    bool is_understood{(arguments.size() == 1U) || (arguments.size() == 3U)};
    if (is_understood)
    {
        options.configuration_file = arguments[0U];
    }
    if (arguments.size() == 3U)
    {
        is_understood = (arguments[1U] == "--output");
        options.output_directory = arguments[2U];
    }
    if ((arguments.size() == 1U) && (arguments[0U] == "--list-components"))
    {
        return static_cast<int>(GAF::Examples::list_components(std::cout));
    }
    if (!is_understood)
    {
        std::cerr << "Usage: gaf_run <system file> [--output <directory>]\n"
                     "       gaf_run --list-components\n"
                     "Existing log files in the output directory are replaced.\n";
        return static_cast<int>(Exit_code::wrong_usage);
    }
    return static_cast<int>(GAF::Examples::run(options, std::cout));
}
