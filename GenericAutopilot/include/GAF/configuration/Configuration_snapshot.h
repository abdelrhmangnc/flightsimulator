// A readable record of exactly what a run used.
#ifndef GAF_CONFIGURATION_CONFIGURATION_SNAPSHOT_H
#define GAF_CONFIGURATION_CONFIGURATION_SNAPSHOT_H

#include <GAF/configuration/Configuration_validator.h>

namespace GAF
{

// Lists the input files with their checksums, the components in execution order with every parameter
// in SI (defaults included), and all other settings. Precondition: the description passed validate().
std::string
describe(const System_description& system, const Component_catalog& catalog, const std::vector<std::size_t>& sequence);

// Adler-32 (RFC 1950). Detects accidental changes; it is no protection against deliberate ones.
std::int64_t checksum(std::string_view data) noexcept;
Input_file describe_file(const std::string& path, std::string_view content);

} // namespace GAF

#endif
