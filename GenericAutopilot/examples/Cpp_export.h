// Turns a configuration into C++ for devices that cannot read XML files.
#ifndef GAF_EXAMPLES_CPP_EXPORT_H
#define GAF_EXAMPLES_CPP_EXPORT_H

#include <GAF/configuration/System_description.h>

namespace GAF::Examples
{

// Source of a function "GAF::System_description GAF::Examples::system_configuration()" that returns the
// description. Source locations and checksums of the files are left out. The description must be valid.
std::string to_cpp(const System_description& description);

} // namespace GAF::Examples

#endif
