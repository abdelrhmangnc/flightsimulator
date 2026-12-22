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
