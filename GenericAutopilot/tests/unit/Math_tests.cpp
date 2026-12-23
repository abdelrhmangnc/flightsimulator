#include <GAF/math/Geodesy.h>

#include <Allocation_counter.h>
#include <erfa.h>
#include <gtest/gtest.h>

#include <limits>

using namespace GAF;
using namespace GAF::Math;

namespace
{
constexpr float64 pi{3.14159265358979323846};
constexpr float64 not_a_number{std::numeric_limits<float64>::quiet_NaN()};
using Attitude = Rotation<NED_frame, Body_frame>;
} // namespace

TEST(Rotation, YawTurnsForwardFromNorthToEast)
{
    const Attitude attitude{Attitude::from_yaw_pitch_roll(pi / 2.0, 0.0, 0.0).value()};
    EXPECT_LT((attitude.transform(Vector3::UnitX()) - Vector3::UnitY()).norm(), 1.0e-15);
}

TEST(Rotation, PitchUpRaisesTheNoseAndRollRightLowersTheRightWing)
{
    const Attitude pitched{Attitude::from_yaw_pitch_roll(0.0, 0.1, 0.0).value()};
    EXPECT_LT(pitched.transform(Vector3::UnitX()).z(), 0.0); // down is positive, so up is negative
    const Attitude rolled{Attitude::from_yaw_pitch_roll(0.0, 0.0, 0.1).value()};
    EXPECT_GT(rolled.transform(Vector3::UnitY()).z(), 0.0);
}

// ERFA rotates the reference frame, so its matrix converts NED coordinates to body coordinates.
TEST(Rotation, MatchesErfaForTheSameAttitude)
{
    const float64 yaw{0.7};
    const float64 pitch{-0.3};
    const float64 roll{1.1};
    double body_from_ned[3][3]{};
    eraIr(body_from_ned);
    eraRz(yaw, body_from_ned);
    eraRy(pitch, body_from_ned);
    eraRx(roll, body_from_ned);
    const Matrix3 ours{Attitude::from_yaw_pitch_roll(yaw, pitch, roll).value().inverse().matrix()};
    for (int row{0}; row < 3; ++row)
    {
        for (int column{0}; column < 3; ++column)
        {
            EXPECT_NEAR(ours(row, column), body_from_ned[row][column], 1.0e-15);
        }
    }
}

TEST(Rotation, InverseAndCompositionCancel)
{
    const Attitude attitude{Attitude::from_yaw_pitch_roll(0.7, -0.3, 1.1).value()};
    const Rotation<NED_frame, NED_frame> identity{attitude * attitude.inverse()};
    EXPECT_LT((identity.matrix() - Matrix3::Identity()).norm(), 1.0e-15);
}

TEST(Rotation, RejectsUnusableQuaternions)
{
    EXPECT_EQ(Attitude::from_quaternion(0.0, 0.0, 0.0, 0.0).status().code(), Status_code::invalid_argument);
    EXPECT_EQ(Attitude::from_quaternion(not_a_number, 0.0, 0.0, 0.0).status().code(), Status_code::not_finite);
    EXPECT_EQ(Attitude::from_yaw_pitch_roll(0.0, not_a_number, 0.0).status().code(), Status_code::not_finite);
    // A scaled quaternion describes the same rotation.
    const Attitude scaled{Attitude::from_quaternion(2.0, 0.0, 0.0, 2.0).value()};
    EXPECT_LT((scaled.transform(Vector3::UnitX()) - Vector3::UnitY()).norm(), 1.0e-15);
}

TEST(Rotation, SurvivesStorageAsAPlainValue)
{
    const Attitude attitude{Attitude::from_yaw_pitch_roll(0.7, -0.3, 1.1).value()};
    const Attitude restored{from_value(to_value(attitude)).value()};
    EXPECT_LT((restored.matrix() - attitude.matrix()).norm(), 1.0e-15);
    EXPECT_LT((from_value(Attitude_value{}).value().matrix() - Matrix3::Identity()).norm(), 1.0e-15);
    // A quarter turn to the right about the down axis: w and z are positive.
    const Attitude_value east{to_value(Attitude::from_yaw_pitch_roll(pi / 2.0, 0.0, 0.0).value())};
    EXPECT_NEAR(east.w, std::sqrt(0.5), 1.0e-15);
    EXPECT_NEAR(east.z, std::sqrt(0.5), 1.0e-15);
    EXPECT_EQ(from_value(Attitude_value{0.0, 0.0, 0.0, 0.0}).status().code(), Status_code::invalid_argument);
    EXPECT_EQ(to_value(from_value(Vector3_value{1.0, 2.0, 3.0})), (Vector3_value{1.0, 2.0, 3.0}));
}

TEST(Rotation, TurnsAtAConstantRate)
{
    const Attitude yawed{Attitude::from_rate({0.0, 0.0, 0.5}, 2.0).value()};
    EXPECT_LT((yawed.matrix() - Attitude::from_yaw_pitch_roll(1.0, 0.0, 0.0).value().matrix()).norm(), 1.0e-15);
    EXPECT_LT((Attitude::from_rate(Vector3::Zero(), 5.0).value().matrix() - Matrix3::Identity()).norm(), 1.0e-15);
    EXPECT_EQ(Attitude::from_rate({not_a_number, 0.0, 0.0}, 1.0).status().code(), Status_code::not_finite);
    EXPECT_EQ(Attitude::from_rate({1.0, 0.0, 0.0}, not_a_number).status().code(), Status_code::not_finite);
}

TEST(Geodesy, KnownPointsOnTheEllipsoid)
{
    const Vector3 equator{to_ecef({0.0, 0.0, 0.0}).value()};
    EXPECT_NEAR(equator.x(), 6378137.0, 1.0e-6);
    const Vector3 pole{to_ecef({pi / 2.0, 0.0, 0.0}).value()};
    EXPECT_NEAR(pole.z(), 6356752.314245, 1.0e-6); // published WGS84 semi-minor axis
}

TEST(Geodesy, RoundTripsAcrossTheGlobe)
{
    for (const float64 latitude : {-1.5, -0.6, 0.0, 0.8, 1.5})
    {
        for (const float64 longitude : {-3.0, -1.0, 0.5, 3.0})
        {
            for (const float64 height : {-400.0, 0.0, 12000.0})
            {
                const Geodetic_position back{to_geodetic(to_ecef({latitude, longitude, height}).value()).value()};
                EXPECT_NEAR(back.latitude_rad, latitude, 1.0e-12);
                EXPECT_NEAR(back.longitude_rad, longitude, 1.0e-12);
                EXPECT_NEAR(back.height_m, height, 1.0e-6);
            }
        }
    }
}

TEST(Geodesy, NedAxesPointWhereTheyShould)
{
    const Geodetic_position here{0.8, 0.5, 100.0};
    const auto rotation = ned_from_ecef(here).value();
    const Vector3 origin{to_ecef(here).value()};
    const Vector3 north{to_ecef({0.8 + 1.0e-6, 0.5, 100.0}).value() - origin};
    const Vector3 east{to_ecef({0.8, 0.5 + 1.0e-6, 100.0}).value() - origin};
    const Vector3 up{to_ecef({0.8, 0.5, 101.0}).value() - origin};
    EXPECT_LT((rotation.transform(north).normalized() - Vector3::UnitX()).norm(), 1.0e-5);
    EXPECT_LT((rotation.transform(east).normalized() - Vector3::UnitY()).norm(), 1.0e-5);
    EXPECT_LT((rotation.transform(up).normalized() + Vector3::UnitZ()).norm(), 1.0e-5);
}

TEST(Geodesy, RejectsBadInput)
{
    EXPECT_EQ(to_ecef({2.0, 0.0, 0.0}).status().code(), Status_code::out_of_range);
    EXPECT_EQ(to_ecef({not_a_number, 0.0, 0.0}).status().code(), Status_code::not_finite);
    EXPECT_EQ(ned_from_ecef({2.0, 0.0, 0.0}).status().code(), Status_code::out_of_range);
    EXPECT_EQ(to_geodetic(Vector3{not_a_number, 0.0, 0.0}).status().code(), Status_code::not_finite);
}

TEST(LinearAlgebra, OverflowIsReported)
{
    const Matrix3 tiny{Matrix3::Identity() * 1.0e-300};
    EXPECT_EQ(solve_positive_definite<3>(tiny, Vector3{1.0e300, 0.0, 0.0}).status().code(), Status_code::not_finite);
}

TEST(LinearAlgebra, SolvesAndReportsFailure)
{
    Matrix3 a{Matrix3::Identity() * 4.0};
    a(0, 1) = 1.0;
    a(1, 0) = 1.0;
    const Vector3 b{1.0, 2.0, 3.0};
    const Vector3 x{solve_positive_definite<3>(a, b).value()};
    EXPECT_LT((a * x - b).norm(), 1.0e-14);
    EXPECT_EQ(solve_positive_definite<3>(-a, b).status().code(), Status_code::invalid_argument);
    EXPECT_EQ(solve_positive_definite<3>(Matrix3::Zero(), b).status().code(), Status_code::invalid_argument);
    a(0, 0) = not_a_number;
    EXPECT_EQ(solve_positive_definite<3>(a, b).status().code(), Status_code::not_finite);
}

TEST(Math, DoesNotAllocate)
{
    const std::int64_t before{Testing::allocation_count()};
    Eigen::internal::set_is_malloc_allowed(false);
    const Attitude attitude{Attitude::from_yaw_pitch_roll(0.7, -0.3, 1.1).value()};
    const auto solution = solve_positive_definite<3>(Matrix3::Identity(), attitude.transform(Vector3::UnitX()));
    const auto position = to_geodetic(to_ecef({0.8, 0.5, 100.0}).value());
    Eigen::internal::set_is_malloc_allowed(true);
    EXPECT_TRUE(solution.is_ok() && position.is_ok());
    EXPECT_EQ(Testing::allocation_count(), before);
}
