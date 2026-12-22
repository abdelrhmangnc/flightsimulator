// Dependency ordering by Kahn's algorithm, which needs no recursion.
#include <GAF/configuration/Configuration_validator.h>

#include <algorithm>
#include <map>
#include <set>

namespace GAF
{
namespace
{

using Edge = std::pair<std::size_t, std::size_t>;

std::vector<Edge> collect_edges(const System_description& system)
{
    std::map<std::string, std::size_t> component_indexes{};
    std::map<std::string, std::size_t> writers{};
    for (std::size_t i{0U}; i < system.components.size(); ++i)
    {
        component_indexes.emplace(system.components[i].id, i);
        for (const Connection& output : system.components[i].outputs)
        {
            writers.emplace(output.property, i);
        }
    }
    // A set removes duplicates and gives an order that does not depend on how edges were found.
    std::set<Edge> edges{};
    for (std::size_t i{0U}; i < system.components.size(); ++i)
    {
        for (const Connection& input : system.components[i].inputs)
        {
            const auto writer = writers.find(input.property);
            if (!input.delayed && (writer != writers.end()))
            {
                edges.emplace(writer->second, i);
            }
        }
        for (const Order_constraint& constraint : system.components[i].order)
        {
            const auto earlier = component_indexes.find(constraint.after);
            if (earlier != component_indexes.end())
            {
                edges.emplace(earlier->second, i);
            }
        }
    }
    return std::vector<Edge>{edges.begin(), edges.end()};
}

// Precondition: every component not yet placed has a predecessor that is not placed either.
// Walking backwards must therefore revisit a component, and the walk since then is a cycle.
std::vector<std::size_t> find_cycle(const std::vector<Edge>& edges, const std::vector<bool>& placed)
{
    std::vector<std::size_t> path{};
    auto current = static_cast<std::size_t>(std::find(placed.begin(), placed.end(), false) - placed.begin());
    auto repeated = path.end();
    while (repeated == path.end())
    {
        path.push_back(current);
        const auto incoming = std::find_if(edges.begin(), edges.end(), [&placed, current](const Edge& edge)
                                           { return (edge.second == current) && !placed[edge.first]; });
        current = incoming->first;
        repeated = std::find(path.begin(), path.end(), current);
    }
    std::vector<std::size_t> cycle{repeated, path.end()};
    std::reverse(cycle.begin(), cycle.end());
    return cycle;
}

void report_cycle(const System_description& system, const std::vector<std::size_t>& cycle, Configuration_report& report)
{
    std::string names{};
    for (const std::size_t index : cycle)
    {
        names += "'" + system.components[index].id + "' -> ";
    }
    const Component_description& first{system.components[cycle.front()]};
    names += "'" + first.id + "'";
    report.push_back(
        {Status_code::invalid_configuration, first.where,
         "components depend on each other in a cycle: " + names + "; mark one input delayed=\"true\" to break it"});
}

} // namespace

Result<Execution_order> order_components(const System_description& system, Configuration_report& report)
{
    const std::size_t count{system.components.size()};
    Execution_order order{};
    order.precedence = collect_edges(system);

    std::vector<std::size_t> blockers(count, 0U);
    for (const Edge& edge : order.precedence)
    {
        ++blockers[edge.second];
    }
    std::set<std::size_t> ready{};
    for (std::size_t i{0U}; i < count; ++i)
    {
        if (blockers[i] == 0U)
        {
            ready.insert(i);
        }
    }
    std::vector<bool> placed(count, false);
    while (!ready.empty())
    {
        // The smallest index is the earliest declared component, which makes the order unique.
        const std::size_t next{*ready.begin()};
        ready.erase(ready.begin());
        placed[next] = true;
        order.sequence.push_back(next);
        for (const Edge& edge : order.precedence)
        {
            if (edge.first == next)
            {
                --blockers[edge.second];
                if (blockers[edge.second] == 0U)
                {
                    ready.insert(edge.second);
                }
            }
        }
    }
    if (order.sequence.size() != count)
    {
        report_cycle(system, find_cycle(order.precedence, placed), report);
        return Result<Execution_order>{Status_code::invalid_configuration};
    }
    return Result<Execution_order>{std::move(order)};
}

} // namespace GAF
