// The component types known to an application.
#ifndef GAF_INTERFACES_COMPONENT_CATALOG_H
#define GAF_INTERFACES_COMPONENT_CATALOG_H

#include <GAF/interfaces/Component_descriptor.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace GAF
{

// Can be moved but not copied, because descriptors refer to arrays stored beside them.
class Component_catalog
{
public:
    Component_catalog() = default;
    ~Component_catalog() = default;
    Component_catalog(const Component_catalog&) = delete;
    Component_catalog& operator=(const Component_catalog&) = delete;
    Component_catalog(Component_catalog&&) = default;
    Component_catalog& operator=(Component_catalog&&) = default;

    // Fails with already_exists for a duplicate type, and with another code if the contract is not
    // consistent, for example a duplicate port or a default value outside its bounds.
    Status add(const Component_descriptor& descriptor);
    // Null if the type is unknown. The pointer stays valid while the catalog exists.
    const Component_descriptor* find(std::string_view type_name) const noexcept;
    // Every type in alphabetical order.
    std::vector<std::string> type_names() const;

private:
    struct Entry
    {
        std::vector<Parameter_descriptor> parameters{};
        std::vector<Port_descriptor> inputs{};
        std::vector<Port_descriptor> outputs{};
        Component_descriptor descriptor{}; // refers to the vectors above and to the map key
    };
    std::map<std::string, Entry, std::less<>> entries_{}; // a map never moves its elements
};

} // namespace GAF

#endif
