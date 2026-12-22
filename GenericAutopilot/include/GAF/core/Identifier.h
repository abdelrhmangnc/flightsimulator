// Distinct identifier types, so that one kind of id cannot be passed as another.
#ifndef GAF_CORE_IDENTIFIER_H
#define GAF_CORE_IDENTIFIER_H

#include <cstdint>

namespace GAF
{

template <typename Tag>
struct Identifier
{
    std::uint32_t value{0U};
};

template <typename Tag>
constexpr bool operator==(const Identifier<Tag> a, const Identifier<Tag> b) noexcept
{
    return a.value == b.value;
}

template <typename Tag>
constexpr bool operator!=(const Identifier<Tag> a, const Identifier<Tag> b) noexcept
{
    return !(a == b);
}

struct Component_tag;
struct Property_tag;
using Component_id = Identifier<Component_tag>;
using Property_id = Identifier<Property_tag>;

// Identifies the framework itself as the source of an event or owner of a property.
constexpr Component_id framework_id{0U};

} // namespace GAF

#endif
