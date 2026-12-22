// Fixed-width floating-point type (AV Rule 209). Integers use <cstdint>.
#ifndef GAF_CORE_TYPES_H
#define GAF_CORE_TYPES_H

#include <limits>

namespace GAF
{

using float64 = double;
static_assert(sizeof(float64) == 8U, "float64 must be 64 bits wide");
static_assert(std::numeric_limits<float64>::is_iec559, "float64 must follow IEEE 754 (AV Rule 146)");

} // namespace GAF

#endif
