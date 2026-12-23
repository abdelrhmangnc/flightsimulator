// Physical units, compared and converted during startup only.
#ifndef GAF_CORE_UNIT_H
#define GAF_CORE_UNIT_H

#include <GAF/core/Result.h>
#include <GAF/core/Types.h>

#include <array>
#include <cstdint>
#include <string_view>

namespace GAF
{

struct Unit
{
    // Symbol as written in configuration files.
    std::string_view symbol{"1"};
    // Powers of m, kg, s, A, K, mol, cd, rad. Angle is tracked so that "rad" differs from "1".
    std::array<std::int8_t, 8> exponents{};
    // SI value = value * scale + offset.
    float64 scale{1.0};
    float64 offset{0.0};
};

Result<Unit> find_unit(std::string_view symbol) noexcept;

// Same physical dimension, so a value can be converted.
bool is_same_dimension(const Unit& a, const Unit& b) noexcept;

// True when values in this unit are already SI values.
bool is_si(const Unit& unit) noexcept;

// The SI unit of the same dimension: "rad" for "deg".
Unit si_unit_for(const Unit& unit) noexcept;

float64 to_si(const Unit& unit, float64 value) noexcept;

} // namespace GAF

#endif
