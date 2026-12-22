// Assertion reporting.
#include <GAF/core/Assertion.h>

#include <exception>
#include <iostream>

namespace GAF
{

void assertion_failed(const char* const condition, const char* const file, const std::int32_t line) noexcept
{
    std::cerr << file << ':' << line << ": assertion failed: " << condition << '\n' << std::flush;
    std::terminate();
}

bool assertions_enabled() noexcept
{
    constexpr bool enabled{GAF_ASSERTIONS_ENABLED != 0};
    return enabled;
}

} // namespace GAF
