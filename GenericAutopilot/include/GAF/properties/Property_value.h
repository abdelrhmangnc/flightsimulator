// The value types a property can hold.
#ifndef GAF_PROPERTIES_PROPERTY_VALUE_H
#define GAF_PROPERTIES_PROPERTY_VALUE_H

#include <GAF/core/Result.h>
#include <GAF/core/Spatial_values.h>
#include <GAF/core/Types.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

namespace GAF
{

// Fixed-capacity text, always terminated by a zero character.
using Text = std::array<char, 64>;

// Enumerators are in the same order as the alternatives of Property_value.
enum class Property_type : std::uint8_t
{
    boolean,
    int32,
    uint32,
    int64,
    real64,
    text,
    vector3,
    attitude
};
using Property_value =
    std::variant<bool, std::int32_t, std::uint32_t, std::int64_t, float64, Text, Vector3_value, Attitude_value>;

constexpr Property_type type_of(const Property_value& value) noexcept
{
    return static_cast<Property_type>(value.index());
}

template <typename T>
constexpr Property_type type_for() noexcept
{
    return type_of(Property_value{std::in_place_type<T>});
}
static_assert(type_for<float64>() == Property_type::real64);
static_assert(type_for<Text>() == Property_type::text);
static_assert(type_for<Attitude_value>() == Property_type::attitude);

// How many float64 values make up one value: 1, 3, or 4. Zero for types not made of float64.
constexpr std::size_t element_count(const Property_type type) noexcept
{
    return (type == Property_type::real64)     ? 1U
           : (type == Property_type::vector3)  ? 3U
           : (type == Property_type::attitude) ? 4U
                                               : 0U;
}

// Name used in configuration files.
std::string_view to_text(Property_type type) noexcept;

// Fails with out_of_range if the text does not fit.
Result<Text> make_text(std::string_view text) noexcept;
std::string_view view(const Text& text) noexcept;

// Room for any number, vector, or attitude as text.
using Value_buffer = std::array<char, 104>;
// Shortest text that parse_value() turns back into the same value. Refers to the buffer, or to the
// value itself if that is text.
std::string_view to_text(const Property_value& value, Value_buffer& buffer) noexcept;

// Converts configuration text. Rejects trailing characters, overflow, NaN, and infinity. The numbers of a
// vector (x y z) or attitude (w x y z) are separated by spaces.
Result<Property_value> parse_value(Property_type type, std::string_view text) noexcept;

} // namespace GAF

#endif
