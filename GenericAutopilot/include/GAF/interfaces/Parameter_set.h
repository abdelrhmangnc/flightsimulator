// Parameters of one component: validated, defaulted, and converted to SI.
#ifndef GAF_INTERFACES_PARAMETER_SET_H
#define GAF_INTERFACES_PARAMETER_SET_H

#include <GAF/properties/Property_value.h>

#include <map>
#include <string>

namespace GAF
{

class Parameter_set
{
public:
    // Replaces any earlier value with the same name.
    void set(const std::string& name, const Property_value& value)
    {
        values_.insert_or_assign(name, value);
    }

    // Null if there is no such parameter.
    const Property_value* find(const std::string_view name) const noexcept
    {
        const auto found = values_.find(name);
        return (found != values_.end()) ? &found->second : nullptr;
    }

    // Fails with not_found, or with type_mismatch if T is not the declared type.
    template <typename T>
    Result<T> get(const std::string_view name) const
    {
        const auto found = values_.find(name);
        if (found == values_.end())
        {
            return Result<T>{Status_code::not_found};
        }
        const T* const value{std::get_if<T>(&found->second)};
        return (value != nullptr) ? Result<T>{*value} : Result<T>{Status_code::type_mismatch};
    }

private:
    std::map<std::string, Property_value, std::less<>> values_{};
};

} // namespace GAF

#endif
