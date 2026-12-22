// Framework time, held as whole nanoseconds. Never wall-clock date or time of day.
#ifndef GAF_CORE_TIME_H
#define GAF_CORE_TIME_H

#include <cstdint>

namespace GAF
{

class Duration
{
public:
    constexpr Duration() noexcept = default;
    static constexpr Duration from_ns(const std::int64_t ns) noexcept
    {
        return Duration{ns};
    }
    constexpr std::int64_t ns() const noexcept
    {
        return ns_;
    }

private:
    constexpr explicit Duration(const std::int64_t ns) noexcept : ns_{ns}
    {
    }
    std::int64_t ns_{0};
};

// Time since the start of the run.
class Time_point
{
public:
    constexpr Time_point() noexcept = default;
    static constexpr Time_point from_ns(const std::int64_t ns) noexcept
    {
        return Time_point{ns};
    }
    constexpr std::int64_t ns() const noexcept
    {
        return ns_;
    }

private:
    constexpr explicit Time_point(const std::int64_t ns) noexcept : ns_{ns}
    {
    }
    std::int64_t ns_{0};
};

constexpr Duration operator-(const Time_point later, const Time_point earlier) noexcept
{
    return Duration::from_ns(later.ns() - earlier.ns());
}

// Time of a tick. Exact for any tick count: nothing accumulates, and splitting off whole seconds
// keeps the product from overflowing. Precondition: base_rate_hz > 0.
constexpr Time_point tick_time(const std::int64_t tick, const std::int32_t base_rate_hz) noexcept
{
    constexpr std::int64_t ns_per_s{1'000'000'000};
    const std::int64_t rate{base_rate_hz};
    return Time_point::from_ns(((tick / rate) * ns_per_s) + (((tick % rate) * ns_per_s) / rate));
}

} // namespace GAF

#endif
