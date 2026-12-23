// Fixed-size vectors and matrices, backed by Eigen (decision D14).
// Do not store Eigen expressions in "auto" variables: they can refer to expired temporaries.
#ifndef GAF_MATH_LINEAR_ALGEBRA_H
#define GAF_MATH_LINEAR_ALGEBRA_H

#include <GAF/core/Result.h>
#include <GAF/core/Spatial_values.h>
#include <GAF/core/Types.h>

#include <Eigen/Cholesky>
#include <Eigen/Core>

namespace GAF::Math
{

template <std::int32_t Rows, std::int32_t Columns>
using Matrix = Eigen::Matrix<float64, Rows, Columns>;
template <std::int32_t Rows>
using Vector = Matrix<Rows, 1>;
using Vector3 = Vector<3>;
using Matrix3 = Matrix<3, 3>;

// To and from the plain type that properties hold.
inline Vector3 from_value(const Vector3_value& value) noexcept
{
    return Vector3{value.x, value.y, value.z};
}
inline Vector3_value to_value(const Vector3& vector) noexcept
{
    return {vector.x(), vector.y(), vector.z()};
}

// Solves a * x = b for a symmetric positive-definite matrix, reading only its lower triangle.
// Fails with not_finite for bad input, and invalid_argument if a is not positive definite.
template <std::int32_t N>
Result<Vector<N>> solve_positive_definite(const Matrix<N, N>& a, const Vector<N>& b) noexcept
{
    static_assert(N > 0, "only fixed-size matrices are supported");
    if (!a.allFinite() || !b.allFinite())
    {
        return Result<Vector<N>>{Status_code::not_finite};
    }
    const Eigen::LLT<Matrix<N, N>> factor{a};
    if (factor.info() != Eigen::Success)
    {
        return Result<Vector<N>>{Status_code::invalid_argument};
    }
    const Vector<N> x{factor.solve(b)};
    if (!x.allFinite())
    {
        return Result<Vector<N>>{Status_code::not_finite};
    }
    return Result<Vector<N>>{x};
}

} // namespace GAF::Math

#endif
