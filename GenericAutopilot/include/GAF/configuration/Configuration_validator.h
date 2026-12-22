// Semantic checks that an XML schema cannot express.
#ifndef GAF_CONFIGURATION_CONFIGURATION_VALIDATOR_H
#define GAF_CONFIGURATION_CONFIGURATION_VALIDATOR_H

#include <GAF/configuration/System_description.h>
#include <GAF/interfaces/Component_catalog.h>
#include <GAF/interfaces/Parameter_set.h>

#include <cstddef>
#include <utility>

namespace GAF
{

// Checks the whole description, including the execution order. Adds every problem to the report.
// Fails with invalid_configuration if it added any.
Status validate(const System_description& system, const Component_catalog& catalog, Configuration_report& report);

// Properties the framework itself writes. Components may read them, and configuration may record
// them, but may not define them again. Timing measurements are deliberately not among them,
// because they would make simulated results depend on the speed of the computer.
std::vector<Property_definition> framework_properties(const System_description& system);

// Path of the property that holds a component's lifecycle state.
std::string component_status_path(const std::string& component_id);

// Converts a component's settings into typed SI values and fills in defaults.
Result<Parameter_set> resolve_parameters(const Component_description& component,
                                         const Component_descriptor& descriptor,
                                         Configuration_report& report);

// Indexes refer to System_description::components.
struct Execution_order
{
    std::vector<std::size_t> sequence{};
    std::vector<std::pair<std::size_t, std::size_t>> precedence{}; // first must run before second
};

// Orders components so that producers run before their consumers. Delayed inputs impose no order.
// Components that are not related keep their declaration order. Fails if there is a cycle.
Result<Execution_order> order_components(const System_description& system, Configuration_report& report);

} // namespace GAF

#endif
