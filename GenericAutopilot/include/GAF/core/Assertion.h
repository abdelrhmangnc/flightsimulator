// Precondition check for programming errors, not for bad input. Bad input returns a Status.
// Deviation DEV-6 (AV Rule 29): a macro is the only C++17 way to capture the caller's location.
#ifndef GAF_CORE_ASSERTION_H
#define GAF_CORE_ASSERTION_H

#include <cstdint>

namespace GAF
{

// Reports the location on the error stream and terminates.
[[noreturn]] void assertion_failed(const char* condition, const char* file, std::int32_t line) noexcept;

// False when the project is configured with GAF_ASSERTIONS=OFF.
bool assertions_enabled() noexcept;

} // namespace GAF

#define GAF_ASSERT(condition)                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        if (GAF::assertions_enabled() && !(condition))                                                                 \
        {                                                                                                              \
            GAF::assertion_failed(#condition, __FILE__, __LINE__);                                                     \
        }                                                                                                              \
    } while (false)

#endif
