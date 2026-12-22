// Deviation DEV-11 (AV Rule 97): ERFA's C interface requires plain arrays.
#include <GAF/math/Geodesy.h>

#include <erfa.h>
#include <erfam.h>

#include <cmath>

namespace GAF::Math
{
namespace
{

constexpr float64 half_pi{1.57079632679489661923};

Status check(const Geodetic_position& position) noexcept
{
    if (!std::isfinite(position.latitude_rad) || !std::isfinite(position.longitude_rad) ||
        !std::isfinite(position.height_m))
    {
        return Status{Status_code::not_finite};
    }
    if (std::abs(position.latitude_rad) > half_pi)
    {
        return Status{Status_code::out_of_range};
    }
    return Status{};
}

} // namespace

Result<Vector3> to_ecef(const Geodetic_position& position) noexcept
{
    const Status status{check(position)};
    if (!status.is_ok())
    {
        return Result<Vector3>{status.code()};
    }
    float64 xyz[3]{};
    if (eraGd2gc(ERFA_WGS84, position.longitude_rad, position.latitude_rad, position.height_m, xyz) != 0)
    {
        return Result<Vector3>{Status_code::invalid_argument};
    }
    return Result<Vector3>{Vector3{xyz[0], xyz[1], xyz[2]}};
}

Result<Geodetic_position> to_geodetic(const Vector3& ecef_m) noexcept
{
    if (!ecef_m.allFinite())
    {
        return Result<Geodetic_position>{Status_code::not_finite};
    }
    float64 xyz[3]{ecef_m.x(), ecef_m.y(), ecef_m.z()};
    Geodetic_position position{};
    if (eraGc2gd(ERFA_WGS84, xyz, &position.longitude_rad, &position.latitude_rad, &position.height_m) != 0)
    {
        return Result<Geodetic_position>{Status_code::invalid_argument};
    }
    return Result<Geodetic_position>{position};
}

Result<Rotation<NED_frame, ECEF_frame>> ned_from_ecef(const Geodetic_position& position) noexcept
{
    using Ned_from_ecef = Rotation<NED_frame, ECEF_frame>;
    const Status status{check(position)};
    if (!status.is_ok())
    {
        return Result<Ned_from_ecef>{status.code()};
    }
    // Turning the ECEF axes by the longitude about z, then by -(latitude + pi/2) about y, gives the
    // north, east, down axes.
    const Result<Rotation<ECEF_frame, NED_frame>> ecef_from_ned{Rotation<ECEF_frame, NED_frame>::from_yaw_pitch_roll(
        position.longitude_rad, -(position.latitude_rad + half_pi), 0.0)};
    if (!ecef_from_ned.is_ok())
    {
        return Result<Ned_from_ecef>{ecef_from_ned.status().code()};
    }
    return Result<Ned_from_ecef>{ecef_from_ned.value().inverse()};
}

} // namespace GAF::Math
