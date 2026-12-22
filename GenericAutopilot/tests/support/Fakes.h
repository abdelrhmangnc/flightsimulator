// Controllable stand-ins for time sources, event sinks, and components.
#ifndef GAF_TESTS_FAKES_H
#define GAF_TESTS_FAKES_H

#include <GAF/components/Component_registry.h>
#include <GAF/configuration/System_description.h>
#include <GAF/hal/Diagnostic_sink.h>
#include <GAF/hal/Time_service.h>

#include <map>
#include <string>
#include <vector>

namespace GAF::Testing
{

class Fake_time final : public HAL::Time_service
{
public:
    Time_point now() const noexcept override
    {
        return Time_point::from_ns(now_ns);
    }
    Status wait_until(const Time_point time) noexcept override
    {
        now_ns = (time.ns() > now_ns) ? time.ns() : now_ns;
        return fail ? Status{Status_code::io_error} : Status{};
    }
    std::int64_t now_ns{0};
    bool fail{false};
};

class Fake_stopwatch final : public HAL::Stopwatch
{
public:
    Duration elapsed() const noexcept override
    {
        return Duration::from_ns(elapsed_ns);
    }
    std::int64_t elapsed_ns{0};
};

class Collecting_sink final : public HAL::Diagnostic_sink
{
public:
    Status consume(const Event& event) noexcept override
    {
        events.push_back(event);
        return fail ? Status{Status_code::io_error} : Status{};
    }
    std::int64_t count(const Event_code code) const
    {
        std::int64_t result{0};
        for (const Event& event : events)
        {
            result += (event.code == code) ? 1 : 0;
        }
        return result;
    }
    std::vector<Event> events{};
    bool fail{false};
};

// What all probe components of a test share.
struct Probe_script
{
    // Calls in order, such as "a.initialize". Execution is recorded only if record_execution is set.
    std::vector<std::string> calls{};
    bool record_execution{true};
    // Call to fail, such as "a.enable". For execute, fail_at gives the tick.
    std::string fail_call{};
    std::int64_t fail_at{0};
    std::map<std::string, Component_report> reports{};
    // Run time that each execution takes on the fake clocks.
    std::map<std::string, std::int64_t> cost_ns{};
    Fake_time* time{nullptr};
    Fake_stopwatch* stopwatch{nullptr};
};

inline const Unit probe_unit{"m", {{1, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0};
inline const Parameter_descriptor probe_parameters[]{
    {"name", Property_type::text, {}, {}, {}, {}},
    {"skip-binding", Property_type::boolean, {}, Property_value{false}, {}, {}}};
inline const Port_descriptor probe_inputs[]{{"in", Property_type::real64, probe_unit, false}};
inline const Port_descriptor probe_outputs[]{{"out", Property_type::real64, probe_unit, true}};
inline const Component_descriptor probe_type{"test.probe", Span<const Parameter_descriptor>{probe_parameters},
                                             Span<const Port_descriptor>{probe_inputs},
                                             Span<const Port_descriptor>{probe_outputs}};

// Writes in + 1, or the number of its own executions if the input is not usable.
class Probe final : public Component
{
public:
    explicit Probe(Probe_script& script) : script_{script}
    {
    }
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        name_ = std::string{view(parameters.get<Text>("name").value())};
        const bool skip{parameters.get<bool>("skip-binding").value()};
        const Status in{ports.bind("in", input_)};
        const Status out{skip ? Status{} : ports.bind("out", output_)};
        const Status called{call("configure")};
        return !in.is_ok() ? in : (!out.is_ok() ? out : called);
    }
    Status initialize() override
    {
        return call("initialize");
    }
    Status reset() noexcept override
    {
        executions_ = 0;
        return call("reset");
    }
    Status enable() noexcept override
    {
        return call("enable");
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<float64> sample{input_.read(context.now)};
        ++executions_;
        const float64 value{(sample.quality == Quality::valid) ? sample.value + 1.0
                                                               : static_cast<float64>(executions_)};
        if (script_.record_execution)
        {
            script_.calls.push_back(name_ + "@" + std::to_string(context.tick));
        }
        spend_time();
        const bool fails{(script_.fail_call == name_ + ".execute") && (context.tick == script_.fail_at)};
        return fails ? Status{Status_code::unavailable_data} : output_.write(value, context.now);
    }
    Status disable() noexcept override
    {
        return call("disable");
    }
    void shutdown() noexcept override
    {
        static_cast<void>(call("shutdown"));
    }
    Component_report report() const noexcept override
    {
        const auto found = script_.reports.find(name_);
        return (found != script_.reports.end()) ? found->second : Component_report{};
    }

private:
    Status call(const std::string& operation) noexcept
    {
        script_.calls.push_back(name_ + "." + operation);
        return (script_.calls.back() == script_.fail_call) ? Status{Status_code::unavailable_data} : Status{};
    }
    void spend_time() noexcept
    {
        const auto cost = script_.cost_ns.find(name_);
        if (cost != script_.cost_ns.end())
        {
            if (script_.time != nullptr)
            {
                script_.time->now_ns += cost->second;
            }
            if (script_.stopwatch != nullptr)
            {
                script_.stopwatch->elapsed_ns += cost->second;
            }
        }
    }

    Probe_script& script_;
    std::string name_{};
    std::int64_t executions_{0};
    Input_port<float64> input_{};
    Output_port<float64> output_{};
};

inline Component_registry make_probe_registry(Probe_script& script)
{
    Component_registry registry{};
    static_cast<void>(registry.add(probe_type, [&script] { return std::make_unique<Probe>(script); }));
    return registry;
}

// Adds a probe that writes property "/<id>" and, if source is not empty, reads "/<source>".
inline Component_description&
add_probe(System_description& system, const std::string& id, const std::string& source, const std::int32_t rate_hz)
{
    Property_declaration property{};
    property.definition.path = "/" + id;
    property.definition.unit = probe_unit;
    system.properties.push_back(property);

    Component_description component{};
    component.id = id;
    component.type = "test.probe";
    component.rate_hz = rate_hz;
    component.parameters.push_back({"name", id, "1", {}});
    if (!source.empty())
    {
        component.inputs.push_back({"in", "/" + source, {}, false, {}});
    }
    component.outputs.push_back({"out", "/" + id, {}, false, {}});
    system.components.push_back(component);
    return system.components.back();
}

} // namespace GAF::Testing

#endif
