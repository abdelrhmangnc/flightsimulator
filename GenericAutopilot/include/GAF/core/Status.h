// Outcome of an operation that can fail.
#ifndef GAF_CORE_STATUS_H
#define GAF_CORE_STATUS_H

#include <cstdint>
#include <string_view>

namespace GAF
{

enum class Status_code : std::uint8_t
{
    ok,
    invalid_argument,
    not_found,
    already_exists,
    type_mismatch,
    unit_mismatch,
    out_of_range,
    not_finite,
    permission_denied,
    invalid_state,
    capacity_exceeded,
    invalid_configuration,
    unavailable_data,
    end_of_data,
    io_error,
    component_fault,
    frame_mismatch // last, because event logs contain the numbers
};

std::string_view to_text(Status_code code) noexcept;

class [[nodiscard]] Status
{
public:
    constexpr Status() noexcept = default;
    constexpr explicit Status(const Status_code code) noexcept : code_{code}
    {
    }
    constexpr bool is_ok() const noexcept
    {
        return code_ == Status_code::ok;
    }
    constexpr Status_code code() const noexcept
    {
        return code_;
    }

private:
    Status_code code_{Status_code::ok};
};

} // namespace GAF

#endif
