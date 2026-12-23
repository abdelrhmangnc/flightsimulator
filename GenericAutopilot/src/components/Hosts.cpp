// Host components.
#include <GAF/components/Channel_ports.h>
#include <GAF/components/Hosts.h>

#include <utility>

namespace GAF
{
namespace
{

// Parts that are the same in every host.
class Host : public Component
{
public:
    Status initialize() override
    {
        return Status{};
    }
    Status enable() noexcept override
    {
        return Status{};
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
};

// Runs anything that turns input samples into output values: a controller or a vehicle.
template <typename Traits>
class Model_host final : public Host
{
public:
    using Model = typename Traits::Model;
    explicit Model_host(std::unique_ptr<Model> model) : model_{std::move(model)}
    {
    }
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        values_.resize(HAL::element_count(Traits::outputs(*model_)));
        Status status{inputs_.bind(Traits::inputs(*model_), ports)};
        if (status.is_ok())
        {
            status = outputs_.bind(Traits::outputs(*model_), ports);
        }
        return status.is_ok() ? model_->configure(parameters) : status;
    }
    Status initialize() override
    {
        return model_->reset();
    }
    Status reset() noexcept override
    {
        return model_->reset();
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Status status{
            Traits::run(*model_, context, inputs_.read(context.now), Span<float64>{values_.data(), values_.size()})};
        if (!status.is_ok())
        {
            return status;
        }
        const Span<Sample<float64>> samples{outputs_.samples()};
        for (std::size_t i{0U}; i < values_.size(); ++i)
        {
            samples[i] = Sample<float64>{values_[i], context.now, Quality::valid};
        }
        return outputs_.write();
    }

private:
    std::unique_ptr<Model> model_;
    Channel_inputs inputs_{};
    Channel_outputs outputs_{};
    std::vector<float64> values_{};
};

struct Controller_traits
{
    using Model = Controller;
    static Span<const HAL::Channel_descriptor> inputs(const Controller& controller) noexcept
    {
        return controller.inputs();
    }
    static Span<const HAL::Channel_descriptor> outputs(const Controller& controller) noexcept
    {
        return controller.demands();
    }
    static Status run(Controller& controller,
                      const Execution_context& context,
                      const Span<const Sample<float64>> inputs,
                      const Span<float64> outputs) noexcept
    {
        return controller.update(context.now, context.step, inputs, outputs);
    }
};

struct Vehicle_traits
{
    using Model = Vehicle_adapter;
    static Span<const HAL::Channel_descriptor> inputs(const Vehicle_adapter& vehicle) noexcept
    {
        return vehicle.demands();
    }
    static Span<const HAL::Channel_descriptor> outputs(const Vehicle_adapter& vehicle) noexcept
    {
        return vehicle.states();
    }
    static Status run(Vehicle_adapter& vehicle,
                      const Execution_context& context,
                      const Span<const Sample<float64>> inputs,
                      const Span<float64> outputs) noexcept
    {
        return vehicle.step(context.now, context.step, inputs, outputs);
    }
};

class Sensor_host final : public Host
{
public:
    explicit Sensor_host(std::unique_ptr<HAL::Sensor_provider> sensor) : sensor_{std::move(sensor)}
    {
    }
    Status configure(const Parameter_set& /*parameters*/, Port_binder& ports) override
    {
        return outputs_.bind(sensor_->channels(), ports);
    }
    Status initialize() override
    {
        return sensor_->reset();
    }
    Status reset() noexcept override
    {
        return sensor_->reset();
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Status status{sensor_->poll(context.now, outputs_.samples())};
        return status.is_ok() ? outputs_.write() : status;
    }

private:
    std::unique_ptr<HAL::Sensor_provider> sensor_;
    Channel_outputs outputs_{};
};

Span<const Port_descriptor> view_of(const std::vector<Port_descriptor>& ports) noexcept
{
    return Span<const Port_descriptor>{ports.data(), ports.size()};
}

template <typename Traits, typename Factory>
Status register_model(Component_registry& registry, const std::string& type_name, Factory factory)
{
    const std::unique_ptr<typename Traits::Model> example{factory ? factory() : nullptr};
    if (example == nullptr)
    {
        return Status{Status_code::invalid_argument};
    }
    const std::vector<Port_descriptor> inputs{ports_for(Traits::inputs(*example), true)};
    const std::vector<Port_descriptor> outputs{ports_for(Traits::outputs(*example), false)};
    return registry.add({type_name, example->parameters(), view_of(inputs), view_of(outputs)},
                        [factory = std::move(factory)]() -> std::unique_ptr<Component>
                        {
                            std::unique_ptr<typename Traits::Model> model{factory()};
                            return (model != nullptr) ? std::make_unique<Model_host<Traits>>(std::move(model))
                                                      : nullptr;
                        });
}

} // namespace

Status register_controller(Component_registry& registry, const std::string& type_name, Controller_factory factory)
{
    return register_model<Controller_traits>(registry, type_name, std::move(factory));
}

Status register_vehicle(Component_registry& registry, const std::string& type_name, Vehicle_factory factory)
{
    return register_model<Vehicle_traits>(registry, type_name, std::move(factory));
}

Status register_sensor(Component_registry& registry, const std::string& type_name, Sensor_factory factory)
{
    const std::unique_ptr<HAL::Sensor_provider> example{factory ? factory() : nullptr};
    if (example == nullptr)
    {
        return Status{Status_code::invalid_argument};
    }
    const std::vector<Port_descriptor> outputs{ports_for(example->channels(), false)};
    return registry.add({type_name, {}, {}, view_of(outputs)},
                        [factory = std::move(factory)]() -> std::unique_ptr<Component>
                        {
                            std::unique_ptr<HAL::Sensor_provider> sensor{factory()};
                            return (sensor != nullptr) ? std::make_unique<Sensor_host>(std::move(sensor)) : nullptr;
                        });
}

} // namespace GAF
