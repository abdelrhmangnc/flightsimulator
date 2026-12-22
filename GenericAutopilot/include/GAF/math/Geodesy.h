// WGS84 Earth geometry, computed by ERFA (decision D14).
#ifndef GAF_MATH_GEODESY_H
#define GAF_MATH_GEODESY_H

#include <GAF/math/Rotation.h>

namespace GAF::Math
{

struct Geodetic_position
{
    float64 latitude_rad{0.0};  // positive north, -pi/2 to pi/2
    float64 longitude_rad{0.0}; // positive east
    float64 height_m{0.0};      // above the WGS84 ellipsoid, not above sea level
};

// Fails with not_finite, or with out_of_range for an impossible latitude.
Result<Vector3> to_ecef(const Geodetic_position& position) noexcept;

// Fails with not_finite.
Result<Geodetic_position> to_geodetic(const Vector3& ecef_m) noexcept;

// Orientation of the local north-east-down frame at a position. Same failures as to_ecef.
Result<Rotation<NED_frame, ECEF_frame>> ned_from_ecef(const Geodetic_position& position) noexcept;

} // namespace GAF::Math

#endif
