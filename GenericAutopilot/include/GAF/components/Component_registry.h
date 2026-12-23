// Creates components by type name.
#ifndef GAF_COMPONENTS_COMPONENT_REGISTRY_H
#define GAF_COMPONENTS_COMPONENT_REGISTRY_H

#include <GAF/interfaces/Component.h>
#include <GAF/interfaces/Component_catalog.h>

#include <functional>
#include <map>
#include <memory>

namespace GAF
{

// May capture references to services the component needs. This is how a component receives a
// dependency without a global variable.
using Component_factory = std::function<std::unique_ptr<Component>()>;

class Component_registry
{
public:
    // Fails like Component_catalog::add, and with invalid_argument for an empty factory.
    Status add(const Component_descriptor& descriptor, Component_factory factory);
    const Component_catalog& catalog() const noexcept;
    // Null if the type is unknown or its factory returned null.
    std::unique_ptr<Component> create(std::string_view type_name) const;

private:
    Component_catalog catalog_{};
    std::map<std::string, Component_factory, std::less<>> factories_{};
};

} // namespace GAF

#endif
