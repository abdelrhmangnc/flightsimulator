// The component types known to an application.
#ifndef GAF_INTERFACES_COMPONENT_CATALOG_H
#define GAF_INTERFACES_COMPONENT_CATALOG_H

#include <GAF/interfaces/Component_descriptor.h>

#include <vector>

namespace GAF
{

class Component_catalog
{
public:
    // Fails with already_exists for a duplicate type, and with another code if the contract is not
    // consistent, for example a duplicate port or a default value outside its bounds.
    Status add(const Component_descriptor& descriptor);
    // Null if the type is unknown. The pointer is valid until the next add().
    const Component_descriptor* find(std::string_view type_name) const noexcept;

private:
    std::vector<Component_descriptor> descriptors_{};
};

} // namespace GAF

#endif
