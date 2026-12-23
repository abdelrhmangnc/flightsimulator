// A complete simulated vehicle. docs/developer-guide.md explains it.
#include <Cart.h>

#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>

#include <algorithm>

namespace GAF::Tutorial
{
namespace
{

constexpr float64 track_end_m{100.0};
constexpr HAL::Channel_descriptor cart_demands[]{{"throttle", Units::one, -1.0, 1.0}};
constexpr HAL::Channel_descriptor cart_states[]{{"position", Units::meter, -track_end_m, track_end_m}};
const Parameter_descriptor cart_parameters[]{
    {"top-speed", Property_type::real64, Units::meter_per_second, Property_value{1.0}, 0.0, 10.0},
};

class Cart final : public Vehicle_adapter
{
public:
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{cart_parameters};
    }
    Span<const HAL::Channel_descriptor> demands() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{cart_demands};
    }
    Span<const HAL::Channel_descriptor> states() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{cart_states};
    }
    Status configure(const Parameter_set& values) override
    {
        top_speed_m_s_ = values.get<float64>("top-speed").value();
        return Status{};
    }
    Status reset() noexcept override
    {
        position_m_ = 0.0;
        return Status{};
    }
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        constexpr float64 ns_per_s{1.0e9};
        // Without a valid demand the cart stands still.
        const float64 throttle{(demands[0U].quality == Quality::valid) ? demands[0U].value : 0.0};
        position_m_ += throttle * top_speed_m_s_ * (static_cast<float64>(step.ns()) / ns_per_s);
        position_m_ = std::clamp(position_m_, -track_end_m, track_end_m);
        states[0U] = position_m_;
        return Status{};
    }

private:
    float64 top_speed_m_s_{0.0};
    float64 position_m_{0.0};
};

} // namespace

Status register_cart(Component_registry& registry)
{
    return register_vehicle(registry, "tutorial.cart", [] { return std::make_unique<Cart>(); });
}

} // namespace GAF::Tutorial
