// SI units for contracts written in C++. Each equals the table entry with the same symbol.
#ifndef GAF_CORE_UNIT_CONSTANTS_H
#define GAF_CORE_UNIT_CONSTANTS_H

#include <GAF/core/Unit.h>

namespace GAF::Units
{

constexpr Unit one{};
constexpr Unit meter{"m", {{1, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0};
constexpr Unit second{"s", {{0, 0, 1, 0, 0, 0, 0, 0}}, 1.0, 0.0};
constexpr Unit radian{"rad", {{0, 0, 0, 0, 0, 0, 0, 1}}, 1.0, 0.0};
constexpr Unit meter_per_second{"m/s", {{1, 0, -1, 0, 0, 0, 0, 0}}, 1.0, 0.0};
constexpr Unit radian_per_second{"rad/s", {{0, 0, -1, 0, 0, 0, 0, 1}}, 1.0, 0.0};

} // namespace GAF::Units

#endif
