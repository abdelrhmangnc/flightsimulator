// Counts heap allocations made through operator new in the whole test program.
#ifndef GAF_TESTS_ALLOCATION_COUNTER_H
#define GAF_TESTS_ALLOCATION_COUNTER_H

#include <cstdint>

namespace GAF::Testing
{

std::int64_t allocation_count() noexcept;

} // namespace GAF::Testing

#endif
