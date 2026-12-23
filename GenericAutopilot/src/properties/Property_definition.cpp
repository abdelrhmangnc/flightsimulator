// Value parsing and definition checks.
#include <GAF/properties/Property_definition.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <system_error>
#include <type_traits>

namespace GAF
{
namespace
{

// In enumerator order.
constexpr std::array<std::string_view, 8> type_names{
    {"bool", "int32", "uint32", "int64", "float64", "text", "vector3", "attitude"}};

template <typename T>
Result<Property_value> parse_number(const std::string_view text) noexcept
{
    T value{};
    const char* const end{text.data() + text.size()};
    const std::from_chars_result outcome{std::from_chars(text.data(), end, value)};
    if (outcome.ec == std::errc::result_out_of_range)
    {
        return Result<Property_value>{Status_code::out_of_range};
    }
    if ((outcome.ec != std::errc{}) || (outcome.ptr != end))
    {
        return Result<Property_value>{Status_code::invalid_argument};
    }
    return Result<Property_value>{Property_value{value}};
}

// Reads exactly N finite numbers separated by spaces.
template <std::size_t N>
Status parse_elements(const std::string_view text, std::array<float64, N>& values) noexcept
{
    const char* next{text.data()};
    const char* const end{text.data() + text.size()};
    bool is_first{true};
    for (float64& value : values)
    {
        const char* const start{std::find_if(next, end, [](const char c) { return c != ' '; })};
        const std::from_chars_result outcome{std::from_chars(start, end, value)};
        if (outcome.ec == std::errc::result_out_of_range)
        {
            return Status{Status_code::out_of_range};
        }
        // Spaces are required between numbers, and not allowed before the first.
        if ((outcome.ec != std::errc{}) || ((start == next) != is_first))
        {
            return Status{Status_code::invalid_argument};
        }
        if (!std::isfinite(value))
        {
            return Status{Status_code::not_finite};
        }
        next = outcome.ptr;
        is_first = false;
    }
    return (next == end) ? Status{} : Status{Status_code::invalid_argument};
}

// Accepts rounding errors, but not a quaternion that was never normalized or has drifted.
bool is_unit_quaternion(const Attitude_value& attitude) noexcept
{
    constexpr float64 tolerance{1.0e-6};
    float64 norm_squared{0.0};
    for (const float64 element : elements(attitude))
    {
        norm_squared += element * element;
    }
    return std::abs(norm_squared - 1.0) <= tolerance;
}

bool is_lower(const char c) noexcept
{
    return (c >= 'a') && (c <= 'z');
}

bool is_segment_character(const char c) noexcept
{
    return is_lower(c) || ((c >= '0') && (c <= '9')) || (c == '-');
}

bool can_have_bounds(const Property_type type) noexcept
{
    return (type != Property_type::boolean) && (type != Property_type::text) && (type != Property_type::attitude);
}

// Bounds are float64. Beyond 2^53 a float64 cannot represent every integer, so such a bound could
// silently accept a neighboring value.
bool is_exact_for(const Property_type type, const float64 bound) noexcept
{
    constexpr float64 exact_limit{9007199254740992.0};
    return (element_count(type) > 0U) || (std::abs(bound) < exact_limit);
}

// A number that is not finite is reported in preference to one out of bounds.
template <std::size_t N>
Status check_numbers(const std::array<float64, N>& numbers,
                     const std::optional<float64>& minimum,
                     const std::optional<float64>& maximum) noexcept
{
    Status result{};
    for (const float64 number : numbers)
    {
        const bool too_low{minimum.has_value() && (number < *minimum)};
        const bool too_high{maximum.has_value() && (number > *maximum)};
        if (!std::isfinite(number))
        {
            return Status{Status_code::not_finite};
        }
        if (too_low || too_high)
        {
            result = Status{Status_code::out_of_range};
        }
    }
    return result;
}

Status check_bounds(const Property_definition& definition) noexcept
{
    for (const std::optional<float64>& bound : {definition.minimum, definition.maximum})
    {
        if (bound.has_value())
        {
            if (!can_have_bounds(definition.type) || !is_exact_for(definition.type, *bound))
            {
                return Status{Status_code::invalid_argument};
            }
            if (!std::isfinite(*bound))
            {
                return Status{Status_code::not_finite};
            }
        }
    }
    if (definition.minimum.has_value() && definition.maximum.has_value() && (*definition.minimum > *definition.maximum))
    {
        return Status{Status_code::invalid_argument};
    }
    return Status{};
}

} // namespace

std::string_view to_text(const Property_type type) noexcept
{
    const auto index = static_cast<std::size_t>(type);
    return (index < type_names.size()) ? type_names[index] : std::string_view{"unknown"};
}

Result<Text> make_text(const std::string_view text) noexcept
{
    Text result{};
    if (text.size() >= result.size())
    {
        return Result<Text>{Status_code::out_of_range};
    }
    std::copy(text.begin(), text.end(), result.begin());
    return Result<Text>{result};
}

std::string_view view(const Text& text) noexcept
{
    const auto end = std::find(text.begin(), text.end(), '\0');
    return std::string_view{text.data(), static_cast<std::size_t>(end - text.begin())};
}

std::string_view to_text(const Property_value& value, Value_buffer& buffer) noexcept
{
    return std::visit(
        [&buffer](const auto& alternative) noexcept -> std::string_view
        {
            using T = std::decay_t<decltype(alternative)>;
            if constexpr (std::is_same_v<T, bool>)
            {
                return alternative ? "true" : "false";
            }
            else if constexpr (std::is_same_v<T, Text>)
            {
                return view(alternative);
            }
            else if constexpr (std::is_same_v<T, Vector3_value> || std::is_same_v<T, Attitude_value>)
            {
                // Always fits: four numbers of 24 characters, and a space after each.
                char* next{buffer.data()};
                for (const float64 element : elements(alternative))
                {
                    next = std::to_chars(next, buffer.data() + buffer.size(), element).ptr;
                    *next = ' ';
                    ++next;
                }
                return std::string_view{buffer.data(), static_cast<std::size_t>(next - buffer.data()) - 1U};
            }
            else
            {
                // Always fits: the longest float64 needs 24 characters.
                const std::to_chars_result end{
                    std::to_chars(buffer.data(), buffer.data() + buffer.size(), alternative)};
                return std::string_view{buffer.data(), static_cast<std::size_t>(end.ptr - buffer.data())};
            }
        },
        value);
}

Result<Property_value> parse_value(const Property_type type, const std::string_view text) noexcept
{
    Result<Property_value> result{Status_code::invalid_argument};
    switch (type)
    {
    case Property_type::boolean:
        if ((text == "true") || (text == "false"))
        {
            result = Result<Property_value>{Property_value{text == "true"}};
        }
        break;
    case Property_type::int32:
        result = parse_number<std::int32_t>(text);
        break;
    case Property_type::uint32:
        result = parse_number<std::uint32_t>(text);
        break;
    case Property_type::int64:
        result = parse_number<std::int64_t>(text);
        break;
    case Property_type::real64:
        result = parse_number<float64>(text);
        if (result.is_ok() && !std::isfinite(std::get<float64>(result.value())))
        {
            result = Result<Property_value>{Status_code::not_finite};
        }
        break;
    case Property_type::text:
    {
        const Result<Text> stored{make_text(text)};
        result = stored.is_ok() ? Result<Property_value>{Property_value{stored.value()}}
                                : Result<Property_value>{stored.status().code()};
        break;
    }
    case Property_type::vector3:
    {
        std::array<float64, 3> xyz{};
        const Status status{parse_elements(text, xyz)};
        result = status.is_ok() ? Result<Property_value>{Property_value{Vector3_value{xyz[0U], xyz[1U], xyz[2U]}}}
                                : Result<Property_value>{status.code()};
        break;
    }
    case Property_type::attitude:
    {
        std::array<float64, 4> wxyz{};
        const Status status{parse_elements(text, wxyz)};
        const Attitude_value attitude{wxyz[0U], wxyz[1U], wxyz[2U], wxyz[3U]};
        result = !status.is_ok()                ? Result<Property_value>{status.code()}
                 : is_unit_quaternion(attitude) ? Result<Property_value>{Property_value{attitude}}
                                                : Result<Property_value>{Status_code::out_of_range};
        break;
    }
    }
    return result;
}

bool is_valid_path(const std::string_view path) noexcept
{
    if (path.empty() || (path.front() != '/'))
    {
        return false;
    }
    bool at_segment_start{false};
    for (const char c : path)
    {
        const bool is_separator{c == '/'};
        if (at_segment_start ? !is_lower(c) : !(is_separator || is_segment_character(c)))
        {
            return false;
        }
        at_segment_start = is_separator;
    }
    return !at_segment_start;
}

Status check_value(const Property_value& value,
                   const std::optional<float64>& minimum,
                   const std::optional<float64>& maximum) noexcept
{
    return std::visit(
        [&minimum, &maximum](const auto& alternative) noexcept -> Status
        {
            using T = std::decay_t<decltype(alternative)>;
            if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, Text>)
            {
                return Status{};
            }
            else if constexpr (std::is_same_v<T, Vector3_value>)
            {
                return check_numbers(elements(alternative), minimum, maximum);
            }
            else if constexpr (std::is_same_v<T, Attitude_value>)
            {
                const Status status{check_numbers(elements(alternative), {}, {})};
                const bool is_usable{!status.is_ok() || is_unit_quaternion(alternative)};
                return is_usable ? status : Status{Status_code::out_of_range};
            }
            else
            {
                return check_numbers(std::array<float64, 1>{{static_cast<float64>(alternative)}}, minimum, maximum);
            }
        },
        value);
}

Status check_frame(const Property_type type, const std::string_view frame) noexcept
{
    const bool is_well_formed{!frame.empty() && is_lower(frame.front()) &&
                              std::all_of(frame.begin(), frame.end(), is_segment_character)};
    const bool is_usable{frame.empty() || (is_well_formed && (type == Property_type::vector3))};
    return is_usable ? Status{} : Status{Status_code::frame_mismatch};
}

Status check_definition(const Property_definition& definition) noexcept
{
    if (!is_valid_path(definition.path))
    {
        return Status{Status_code::invalid_argument};
    }
    if (type_of(definition.default_value) != definition.type)
    {
        return Status{Status_code::type_mismatch};
    }
    if (!is_si(definition.unit))
    {
        return Status{Status_code::unit_mismatch};
    }
    const Status frame{check_frame(definition.type, definition.frame)};
    if (!frame.is_ok())
    {
        return frame;
    }
    const Status bounds{check_bounds(definition)};
    if (!bounds.is_ok())
    {
        return bounds;
    }
    return check_value(definition.default_value, definition.minimum, definition.maximum);
}

} // namespace GAF
