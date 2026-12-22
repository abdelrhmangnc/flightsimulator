// Component factories.
#include <GAF/components/Component_registry.h>

#include <utility>

namespace GAF
{

Status Component_registry::add(const Component_descriptor& descriptor, Component_factory factory)
{
    if (!factory)
    {
        return Status{Status_code::invalid_argument};
    }
    const Status status{catalog_.add(descriptor)};
    if (status.is_ok())
    {
        factories_.emplace(descriptor.type_name, std::move(factory));
    }
    return status;
}

const Component_catalog& Component_registry::catalog() const noexcept
{
    return catalog_;
}

std::unique_ptr<Component> Component_registry::create(const std::string_view type_name) const
{
    const auto found = factories_.find(type_name);
    return (found != factories_.end()) ? found->second() : nullptr;
}

} // namespace GAF
