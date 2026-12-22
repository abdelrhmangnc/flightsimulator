// A value, or the reason there is none.
#ifndef GAF_CORE_RESULT_H
#define GAF_CORE_RESULT_H

#include <GAF/core/Assertion.h>
#include <GAF/core/Status.h>

#include <optional>
#include <utility>

namespace GAF
{

template <typename T>
class [[nodiscard]] Result
{
public:
    explicit Result(T value) : value_{std::move(value)}
    {
    }
    // Precondition: error is not ok.
    explicit Result(const Status_code error) : status_{error}
    {
        GAF_ASSERT(error != Status_code::ok);
    }
    bool is_ok() const noexcept
    {
        return value_.has_value();
    }
    Status status() const noexcept
    {
        return status_;
    }
    // Precondition: is_ok().
    T& value() noexcept
    {
        GAF_ASSERT(value_.has_value());
        return *value_; // NOLINT(bugprone-unchecked-optional-access): asserted above
    }
    const T& value() const noexcept
    {
        GAF_ASSERT(value_.has_value());
        return *value_; // NOLINT(bugprone-unchecked-optional-access): asserted above
    }

private:
    std::optional<T> value_{};
    Status status_{};
};

} // namespace GAF

#endif
