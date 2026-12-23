// Text for status codes.
#include <GAF/core/Status.h>

namespace GAF
{

std::string_view to_text(const Status_code code) noexcept
{
    std::string_view text{"unknown"};
    switch (code)
    {
    case Status_code::ok:
        text = "ok";
        break;
    case Status_code::invalid_argument:
        text = "invalid argument";
        break;
    case Status_code::not_found:
        text = "not found";
        break;
    case Status_code::already_exists:
        text = "already exists";
        break;
    case Status_code::type_mismatch:
        text = "type mismatch";
        break;
    case Status_code::unit_mismatch:
        text = "unit mismatch";
        break;
    case Status_code::out_of_range:
        text = "out of range";
        break;
    case Status_code::not_finite:
        text = "not finite";
        break;
    case Status_code::permission_denied:
        text = "permission denied";
        break;
    case Status_code::invalid_state:
        text = "invalid state";
        break;
    case Status_code::capacity_exceeded:
        text = "capacity exceeded";
        break;
    case Status_code::invalid_configuration:
        text = "invalid configuration";
        break;
    case Status_code::unavailable_data:
        text = "unavailable data";
        break;
    case Status_code::end_of_data:
        text = "end of data";
        break;
    case Status_code::io_error:
        text = "input/output error";
        break;
    case Status_code::component_fault:
        text = "component fault";
        break;
    case Status_code::frame_mismatch:
        text = "frame mismatch";
        break;
    }
    return text;
}

} // namespace GAF
