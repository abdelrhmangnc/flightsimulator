// A complete component. docs/developer-guide.md explains it step by step.
#include <Position_switch.h>

#include <GAF/core/Unit_constants.h>

namespace GAF::Tutorial
{
namespace
{

const Parameter_descriptor parameters[]{
    // Without a default, configuration must set it.
    {"on-above", Property_type::real64, Units::meter, {}, -1000.0, 1000.0},
    // Turns off this far below the limit, so that noise near the limit does not make it flicker.
    {"margin", Property_type::real64, Units::meter, Property_value{0.1}, 0.0, 100.0},
};
const Port_descriptor inputs[]{{"position", Property_type::real64, Units::meter, true}};
const Port_descriptor outputs[]{{"is-on", Property_type::boolean, Units::one, true}};

class Position_switch final : public Component
{
public:
    Status configure(const Parameter_set& values, Port_binder& ports) override
    {
        // Validation has already checked that both exist and are in range.
        on_above_m_ = values.get<float64>("on-above").value();
        margin_m_ = values.get<float64>("margin").value();
        const Status bound{ports.bind("position", position_)};
        return bound.is_ok() ? ports.bind("is-on", is_on_output_) : bound;
    }
    Status initialize() override
    {
        return Status{};
    }
    Status reset() noexcept override
    {
        is_on_ = false;
        return Status{};
    }
    Status enable() noexcept override
    {
        return Status{};
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<float64> position{position_.read(context.now)};
        if (position.quality != Quality::valid)
        {
            // Bad input is not a fault of this component. It passes the problem on.
            is_on_output_.invalidate();
            return Status{};
        }
        const float64 limit_m{is_on_ ? (on_above_m_ - margin_m_) : on_above_m_};
        is_on_ = position.value > limit_m;
        return is_on_output_.write(is_on_, context.now);
    }
    Status disable() noexcept override
    {
        return Status{};
    }
    Component_report report() const noexcept override
    {
        return Component_report{};
    }
    void shutdown() noexcept override
    {
    }

private:
    float64 on_above_m_{0.0};
    float64 margin_m_{0.0};
    bool is_on_{false};
    Input_port<float64> position_{};
    Output_port<bool> is_on_output_{};
};

} // namespace

Status register_position_switch(Component_registry& registry)
{
    return registry.add({"tutorial.position-switch", Span<const Parameter_descriptor>{parameters},
                         Span<const Port_descriptor>{inputs}, Span<const Port_descriptor>{outputs}},
                        [] { return std::make_unique<Position_switch>(); });
}

} // namespace GAF::Tutorial
