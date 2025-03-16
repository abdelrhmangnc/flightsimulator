#pragma once
#include <Types.h>

namespace Base
{
    template <typename T>
    class Tensor
    {
    public:
        // Standard constants
        constexpr static T zero = static_cast<T>(0);
        constexpr static T one = static_cast<T>(1);

        // Mathematical constants
        constexpr static T pi = static_cast<T>(3.14159265358979323846);  // Pi (π)
        constexpr static T half_pi = static_cast<T>(1.57079632679489661923);  // Pi / 2
        constexpr static T two_pi = static_cast<T>(6.28318530717958647692);  // 2 * Pi
        constexpr static T e = static_cast<T>(2.71828182845904523536);  // Euler's number (e)
        constexpr static T phi = static_cast<T>(1.61803398874989484820);  // Golden ratio (φ)

        // Geometric constants
        constexpr static T sqrt2 = static_cast<T>(1.41421356237309504880);  // Square root of 2
        constexpr static T sqrt3 = static_cast<T>(1.73205080756887729353);  // Square root of 3
        constexpr static T sqrt5 = static_cast<T>(2.23606797749978969641);  // Square root of 5
        constexpr static T sqrt10 = static_cast<T>(3.16227766016837933199);  // Square root of 10
        constexpr static T golden_ratio_inverse = static_cast<T>(0.61803398874989484820);  // Inverse of golden ratio (1/φ)

        // Trigonometric constants
        constexpr static T deg_to_rad = pi / static_cast<T>(180);  // Degrees to radians conversion factor
        constexpr static T rad_to_deg = static_cast<T>(180) / pi;  // Radians to degrees conversion factor

        // Physics constants (approximations)
        constexpr static T speed_of_light = static_cast<T>(299792458);  // Speed of light in meters per second (m/s)
        constexpr static T gravitational_constant = static_cast<T>(6.67430e-11);  // Gravitational constant (m^3 kg^-1 s^-2)
        constexpr static T planck_constant = static_cast<T>(6.62607015e-34);  // Planck constant (J·s)

        // Universal constants
        constexpr static T earth_gravity = static_cast<T>(9.80665);  // Earth's gravitational acceleration (m/s²)
        constexpr static T gas_constant = static_cast<T>(8.314462618);  // Universal gas constant (J/(mol·K))

        // Natural logarithms
        constexpr static T ln2 = static_cast<T>(0.69314718055994530942);  // Natural logarithm of 2 (ln(2))
        constexpr static T ln10 = static_cast<T>(2.302585092994046);  // Natural logarithm of 10 (ln(10))

        // Logarithmic constants
        constexpr static T log2e = static_cast<T>(1.44269504088896340736);  // log base 2 of e (log₂(e))
        constexpr static T log10e = static_cast<T>(0.43429448190325182765);  // log base 10 of e (log₁₀(e))

        // Euler's constant (gamma)
        constexpr static T euler_mascheroni = static_cast<T>(0.57721566490153286060);  // Euler-Mascheroni constant (γ)

        // Complex numbers (only relevant in advanced fields, like electrical engineering)
        constexpr static T i = static_cast<T>(0);  // Imaginary unit i (not commonly used in all systems, but useful in electrical engineering and quantum mechanics)

        // Limits & epsilon
        constexpr static T epsilon = static_cast<T>(1e-6);  // Epsilon (used for floating-point comparisons)

        // Angles in radians
        constexpr static T quarter_circle = static_cast<T>(pi / 4);  // 90 degrees in radians
        constexpr static T third_circle = static_cast<T>(pi / 3);  // 120 degrees in radians
        constexpr static T half_circle = pi;  // 180 degrees in radians
    };
}
