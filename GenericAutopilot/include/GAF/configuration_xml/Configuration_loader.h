// Reads configuration files into a System_description.
#ifndef GAF_CONFIGURATION_XML_CONFIGURATION_LOADER_H
#define GAF_CONFIGURATION_XML_CONFIGURATION_LOADER_H

#include <GAF/configuration/System_description.h>
#include <GAF/hal/File_system.h>

namespace GAF
{

// Loads the root file and every file it includes, checking each against its schema. Paths in the
// root file are relative to its directory. Adds every problem to the report, and fails with
// invalid_configuration if it added any. The result still needs validate().
Result<System_description> load_configuration(HAL::File_system& files,
                                              const std::string& root_file,
                                              const std::string& schema_directory,
                                              Configuration_report& report);

} // namespace GAF

#endif
