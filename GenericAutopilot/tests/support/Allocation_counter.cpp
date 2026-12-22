// Replaces every global allocation function so that tests can detect hidden allocations.
// All forms are replaced together: mixing them with the default ones would mismatch new and delete.
#include "Allocation_counter.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace
{

std::atomic<std::int64_t> count{0};

void* allocate(const std::size_t size, const std::size_t alignment) noexcept
{
    ++count;
    // aligned_alloc requires a size that is a multiple of the alignment.
    const std::size_t rounded{((size / alignment) + 1U) * alignment};
    return std::aligned_alloc(alignment, rounded);
}

void* allocate_or_throw(const std::size_t size, const std::size_t alignment)
{
    void* const memory{allocate(size, alignment)};
    if (memory == nullptr)
    {
        throw std::bad_alloc{};
    }
    return memory;
}

constexpr std::size_t normal{alignof(std::max_align_t)};

} // namespace

namespace GAF::Testing
{
std::int64_t allocation_count() noexcept
{
    return count.load();
}
} // namespace GAF::Testing

// clang-format off
void* operator new(std::size_t n) { return allocate_or_throw(n, normal); }
void* operator new[](std::size_t n) { return allocate_or_throw(n, normal); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return allocate(n, normal); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return allocate(n, normal); }
void* operator new(std::size_t n, std::align_val_t a) { return allocate_or_throw(n, static_cast<std::size_t>(a)); }
void* operator new[](std::size_t n, std::align_val_t a) { return allocate_or_throw(n, static_cast<std::size_t>(a)); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { std::free(p); }
void operator delete[](void* p, std::align_val_t) noexcept { std::free(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { std::free(p); }
// clang-format on
