// Rotation between two named coordinate frames.
#ifndef GAF_MATH_ROTATION_H
#define GAF_MATH_ROTATION_H

#include <GAF/math/Linear_algebra.h>

#include <Eigen/Geometry>

#include <cmath>

namespace GAF::Math
{

// The same frames as Frames::body, Frames::ned, and Frames::ecef.
struct Body_frame; // x forward, y right, z down
struct NED_frame;  // north, east, down at a reference point
struct ECEF_frame; // Earth-centered, Earth-fixed

// Converts the coordinates of one physical vector from the From frame to the To frame.
// Both frames are part of the type, so using a rotation backwards does not compile.
template <typename To, typename From>
class Rotation
{
public:
    // Identity: the two frames are aligned.
    Rotation() = default;

    // Normalizes the quaternion. Fails if it is not finite or is close to zero.
    static Result<Rotation> from_quaternion(const float64 w, const float64 x, const float64 y, const float64 z) noexcept
    {
        constexpr float64 smallest_norm{1.0e-6};
        const Eigen::Quaterniond raw{w, x, y, z};
        const float64 norm{raw.norm()};
        if (!std::isfinite(norm))
        {
            return Result<Rotation>{Status_code::not_finite};
        }
        if (norm < smallest_norm)
        {
            return Result<Rotation>{Status_code::invalid_argument};
        }
        return Result<Rotation>{Rotation{raw.normalized()}};
    }

    // Aerospace sequence: From is reached from To by yaw about z, then pitch about y, then roll
    // about x. With To = NED and From = Body these are the usual attitude angles.
    static Result<Rotation>
    from_yaw_pitch_roll(const float64 yaw_rad, const float64 pitch_rad, const float64 roll_rad) noexcept
    {
        if (!std::isfinite(yaw_rad) || !std::isfinite(pitch_rad) || !std::isfinite(roll_rad))
        {
            return Result<Rotation>{Status_code::not_finite};
        }
        const Eigen::Quaterniond q{Eigen::AngleAxisd{yaw_rad, Vector3::UnitZ()} *
                                   Eigen::AngleAxisd{pitch_rad, Vector3::UnitY()} *
                                   Eigen::AngleAxisd{roll_rad, Vector3::UnitX()}};
        return Result<Rotation>{Rotation{q.normalized()}};
    }

    // Turn by a constant angular rate, given in the coordinates of either frame, for a time.
    static Result<Rotation> from_rate(const Vector3& rate_rad_s, const float64 time_s) noexcept
    {
        const float64 speed{rate_rad_s.norm()};
        const float64 angle{speed * time_s};
        if (!std::isfinite(angle))
        {
            return Result<Rotation>{Status_code::not_finite};
        }
        const Vector3 axis{(speed > 0.0) ? Vector3{rate_rad_s / speed} : Vector3{Vector3::UnitX()}};
        return Result<Rotation>{Rotation{Eigen::Quaterniond{Eigen::AngleAxisd{angle, axis}}.normalized()}};
    }

    // Coordinates in To of a vector whose coordinates in From are given.
    Vector3 transform(const Vector3& in_from) const noexcept
    {
        return quaternion_ * in_from;
    }
    Matrix3 matrix() const noexcept
    {
        return quaternion_.toRotationMatrix();
    }
    const Eigen::Quaterniond& quaternion() const noexcept
    {
        return quaternion_;
    }
    Rotation<From, To> inverse() const noexcept
    {
        return Rotation<From, To>{quaternion_.conjugate()};
    }
    // Chains To <- From <- Start. The middle frames must match.
    template <typename Start>
    Rotation<To, Start> operator*(const Rotation<From, Start>& next) const noexcept
    {
        return Rotation<To, Start>{(quaternion_ * next.quaternion_).normalized()};
    }

private:
    template <typename Other_to, typename Other_from>
    friend class Rotation;

    explicit Rotation(const Eigen::Quaterniond& quaternion) noexcept : quaternion_{quaternion}
    {
    }
    Eigen::Quaterniond quaternion_{Eigen::Quaterniond::Identity()};
};

// To and from the plain type that properties hold. Fails like Rotation::from_quaternion().
inline Result<Rotation<NED_frame, Body_frame>> from_value(const Attitude_value& value) noexcept
{
    return Rotation<NED_frame, Body_frame>::from_quaternion(value.w, value.x, value.y, value.z);
}
inline Attitude_value to_value(const Rotation<NED_frame, Body_frame>& attitude) noexcept
{
    const Eigen::Quaterniond& q{attitude.quaternion()};
    return {q.w(), q.x(), q.y(), q.z()};
}

} // namespace GAF::Math

#endif
