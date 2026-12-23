// Replaces every global allocation function so that tests can detect hidden allocations.
// All forms are replaced together: mixing them with the default ones would mismatch new and delete.
// On Windows, allocations made inside the C++ library's DLL are not counted, because a program cannot replace
// the functions of a DLL. Memory from there may be released here, so both must use the same C functions.
#include <Allocation_counter.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace
{

std::atomic<std::int64_t> count{0};

#ifdef _WIN32
void* allocate_aligned(const std::size_t size, const std::size_t alignment) noexcept
{
    return _aligned_malloc(size, alignment);
}
void release_aligned(void* const memory) noexcept
{
    _aligned_free(memory);
}
#else
void* allocate_aligned(const std::size_t size, const std::size_t alignment) noexcept
{
    // aligned_alloc requires a size that is a multiple of the alignment.
    const std::size_t rounded{((size / alignment) + 1U) * alignment};
    return std::aligned_alloc(alignment, rounded);
}
void release_aligned(void* const memory) noexcept
{
    std::free(memory);
}
#endif

void* allocate(const std::size_t size) noexcept
{
    ++count;
    return std::malloc((size == 0U) ? 1U : size);
}

void* allocate(const std::size_t size, const std::size_t alignment) noexcept
{
    ++count;
    return allocate_aligned((size == 0U) ? 1U : size, alignment);
}

void* checked(void* const memory)
{
    if (memory == nullptr)
    {
        throw std::bad_alloc{};
    }
    return memory;
}

} // namespace

namespace GAF::Testing
{
std::int64_t allocation_count() noexcept
{
    return count.load();
}
} // namespace GAF::Testing

// clang-format off
void* operator new(std::size_t n) { return checked(allocate(n)); }
void* operator new[](std::size_t n) { return checked(allocate(n)); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void* operator new(std::size_t n, std::align_val_t a) { return checked(allocate(n, static_cast<std::size_t>(a))); }
void* operator new[](std::size_t n, std::align_val_t a) { return checked(allocate(n, static_cast<std::size_t>(a))); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { release_aligned(p); }
void operator delete[](void* p, std::align_val_t) noexcept { release_aligned(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { release_aligned(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { release_aligned(p); }
// clang-format on
