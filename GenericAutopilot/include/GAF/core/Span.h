// Non-owning view of contiguous elements. C++17 has no std::span.
// Deviation DEV-5 (AV Rule 215): the only class that does pointer arithmetic.
#ifndef GAF_CORE_SPAN_H
#define GAF_CORE_SPAN_H

#include <GAF/core/Assertion.h>

#include <cstddef>

namespace GAF
{

template <typename T>
class Span
{
public:
    constexpr Span() noexcept = default;
    constexpr Span(T* const data, const std::size_t size) noexcept : data_{data}, size_{size}
    {
    }
    // Views a whole array, whose size the compiler deduces.
    template <std::size_t N>
    constexpr explicit Span(T (&array)[N]) noexcept : data_{&array[0]}, size_{N}
    {
    }
    constexpr T* begin() const noexcept
    {
        return data_;
    }
    constexpr T* end() const noexcept
    {
        return data_ + size_;
    }
    constexpr std::size_t size() const noexcept
    {
        return size_;
    }
    // Precondition: index < size().
    constexpr T& operator[](const std::size_t index) const noexcept
    {
        GAF_ASSERT(index < size_);
        return data_[index];
    }

private:
    T* data_{nullptr};
    std::size_t size_{0U};
};

} // namespace GAF

#endif
