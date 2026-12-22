// Connects a component's port members to the properties named in configuration.
#ifndef GAF_INTERFACES_PORT_BINDER_H
#define GAF_INTERFACES_PORT_BINDER_H

#include <GAF/interfaces/Component_descriptor.h>
#include <GAF/properties/Property_store.h>

#include <map>
#include <string>

namespace GAF
{

// Where a port is connected. Ports without an entry are not connected.
struct Port_connection
{
    std::string property{};
    Duration max_age{};  // inputs only
    bool delayed{false}; // inputs only
};
using Port_connections = std::map<std::string, Port_connection, std::less<>>;

class Port_binder
{
public:
    // The store and descriptor must outlive the binder.
    Port_binder(Property_store& store,
                const Component_descriptor& descriptor,
                Component_id owner,
                Port_connections inputs,
                Port_connections outputs);

    // Call once for every port in the component's descriptor. An optional input that is not connected
    // in configuration binds successfully and reads as invalid. Fails if the descriptor has no such
    // port, the type differs, or the port was bound before.
    template <typename T>
    Status bind(std::string_view port_name, Input_port<T>& port);
    template <typename T>
    Status bind(std::string_view port_name, Output_port<T>& port);

    // Name of the first descriptor port that was never bound, or empty if all were.
    std::string_view first_unbound() const noexcept;

private:
    using Bound = std::map<std::string_view, bool>;
    Status start_binding(std::string_view port_name,
                         Property_type type,
                         Span<const Port_descriptor> ports,
                         Bound& bound,
                         const Port_descriptor*& port);

    Property_store& store_;
    const Component_descriptor& descriptor_;
    Component_id owner_;
    Port_connections inputs_;
    Port_connections outputs_;
    Bound bound_inputs_{};
    Bound bound_outputs_{};
};

} // namespace GAF

#endif
