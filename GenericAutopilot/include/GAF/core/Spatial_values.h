// Vector and attitude as plain data, for storing and passing on. Calculations belong to the math library,
// which converts both ways.
#ifndef GAF_CORE_SPATIAL_VALUES_H
#define GAF_CORE_SPATIAL_VALUES_H

#include <GAF/core/Types.h>

#include <array>

namespace GAF
{

// Three numbers with one unit. Whoever publishes one must say in which coordinate frame it is.
struct Vector3_value
{
    float64 x{0.0};
    float64 y{0.0};
    float64 z{0.0};
};

// Orientation of a body (x forward, y right, z down) relative to north-east-down, as a unit quaternion
// that converts body coordinates to north-east-down coordinates. The default is level, facing north.
struct Attitude_value
{
    float64 w{1.0};
    float64 x{0.0};
    float64 y{0.0};
    float64 z{0.0};
};

constexpr std::array<float64, 3> elements(const Vector3_value& value) noexcept
{
    return {{value.x, value.y, value.z}};
}
constexpr std::array<float64, 4> elements(const Attitude_value& value) noexcept
{
    return {{value.w, value.x, value.y, value.z}};
}

// Exactly the same numbers, for finding out whether results repeat. Quaternions of opposite sign describe
// the same attitude, but are not equal here.
inline bool operator==(const Vector3_value& a, const Vector3_value& b) noexcept
{
    return elements(a) == elements(b);
}
inline bool operator==(const Attitude_value& a, const Attitude_value& b) noexcept
{
    return elements(a) == elements(b);
}

} // namespace GAF

#endif
