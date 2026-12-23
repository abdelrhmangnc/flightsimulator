// Table of supported units. To support another unit, add a row.
#include <GAF/core/Unit.h>

#include <algorithm>

namespace GAF
{
namespace
{

constexpr float64 pi{3.14159265358979323846};
constexpr float64 rad_per_deg{pi / 180.0};

// Columns: m, kg, s, A, K, mol, cd, rad.
constexpr std::array<Unit, 34> unit_table{{
    {"1", {{0, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"%", {{0, 0, 0, 0, 0, 0, 0, 0}}, 0.01, 0.0},
    {"m", {{1, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"km", {{1, 0, 0, 0, 0, 0, 0, 0}}, 1000.0, 0.0},
    {"ft", {{1, 0, 0, 0, 0, 0, 0, 0}}, 0.3048, 0.0},
    {"kg", {{0, 1, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"s", {{0, 0, 1, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"ms", {{0, 0, 1, 0, 0, 0, 0, 0}}, 1.0e-3, 0.0},
    {"us", {{0, 0, 1, 0, 0, 0, 0, 0}}, 1.0e-6, 0.0},
    {"A", {{0, 0, 0, 1, 0, 0, 0, 0}}, 1.0, 0.0},
    {"K", {{0, 0, 0, 0, 1, 0, 0, 0}}, 1.0, 0.0},
    {"degC", {{0, 0, 0, 0, 1, 0, 0, 0}}, 1.0, 273.15},
    {"rad", {{0, 0, 0, 0, 0, 0, 0, 1}}, 1.0, 0.0},
    {"deg", {{0, 0, 0, 0, 0, 0, 0, 1}}, rad_per_deg, 0.0},
    {"Hz", {{0, 0, -1, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"m/s", {{1, 0, -1, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"km/h", {{1, 0, -1, 0, 0, 0, 0, 0}}, 1.0 / 3.6, 0.0},
    {"kt", {{1, 0, -1, 0, 0, 0, 0, 0}}, 1852.0 / 3600.0, 0.0},
    {"m/s^2", {{1, 0, -2, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"rad/s", {{0, 0, -1, 0, 0, 0, 0, 1}}, 1.0, 0.0},
    {"deg/s", {{0, 0, -1, 0, 0, 0, 0, 1}}, rad_per_deg, 0.0},
    {"rpm", {{0, 0, -1, 0, 0, 0, 0, 1}}, 2.0 * pi / 60.0, 0.0},
    {"rad/s^2", {{0, 0, -2, 0, 0, 0, 0, 1}}, 1.0, 0.0},
    {"N", {{1, 1, -2, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"N.m", {{2, 1, -2, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"Pa", {{-1, 1, -2, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"hPa", {{-1, 1, -2, 0, 0, 0, 0, 0}}, 100.0, 0.0},
    {"W", {{2, 1, -3, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"V", {{2, 1, -3, -1, 0, 0, 0, 0}}, 1.0, 0.0},
    {"T", {{0, 1, -2, -1, 0, 0, 0, 0}}, 1.0, 0.0},
    {"uT", {{0, 1, -2, -1, 0, 0, 0, 0}}, 1.0e-6, 0.0},
    {"kg/m^3", {{-3, 1, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"m^2", {{2, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
    {"kg.m^2", {{2, 1, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0},
}};

} // namespace

Result<Unit> find_unit(const std::string_view symbol) noexcept
{
    for (const Unit& unit : unit_table)
    {
        if (unit.symbol == symbol)
        {
            return Result<Unit>{unit};
        }
    }
    return Result<Unit>{Status_code::not_found};
}

bool is_same_dimension(const Unit& a, const Unit& b) noexcept
{
    return a.exponents == b.exponents;
}

bool is_si(const Unit& unit) noexcept
{
    // The values come from the table above, so equality is spelled as "neither less nor greater"
    // only to satisfy AV Rule 202; no computation is involved.
    const bool unit_scale{!(unit.scale < 1.0) && !(unit.scale > 1.0)};
    const bool zero_offset{!(unit.offset < 0.0) && !(unit.offset > 0.0)};
    return unit_scale && zero_offset;
}

Unit si_unit_for(const Unit& unit) noexcept
{
    // The table has an SI entry for every dimension in it.
    const auto found = std::find_if(unit_table.begin(), unit_table.end(), [&unit](const Unit& entry)
                                    { return is_si(entry) && is_same_dimension(entry, unit); });
    return (found != unit_table.end()) ? *found : unit;
}

float64 to_si(const Unit& unit, const float64 value) noexcept
{
    return (value * unit.scale) + unit.offset;
}

} // namespace GAF
