// Teaching controllers. For simulation only: see the header.
#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/simulation/Hold_controllers.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace GAF::Simulation
{
namespace
{

constexpr float64 pi{3.14159265358979323846};

// What one controller holds. Inputs are the measurement and its target.
struct Height_axis
{
    static constexpr std::array<HAL::Channel_descriptor, 2> inputs{{
        {"height", Units::meter, 0.0, 500.0},
        {"target", Units::meter, 0.0, 500.0},
    }};
    static constexpr std::array<HAL::Channel_descriptor, 1> demands{{
        {"climb-rate", Units::meter_per_second, -3.0, 3.0},
    }};
    static float64 error(const float64 measured, const float64 target) noexcept
    {
        return target - measured;
    }
};

struct Heading_axis
{
    static constexpr std::array<HAL::Channel_descriptor, 2> inputs{{
        {"heading", Units::radian, -pi, pi},
        {"target", Units::radian, -pi, pi},
    }};
    static constexpr std::array<HAL::Channel_descriptor, 1> demands{{
        {"turn-rate", Units::radian_per_second, -0.5, 0.5},
    }};
    static float64 error(const float64 measured, const float64 target) noexcept
    {
        return std::remainder(target - measured, 2.0 * pi); // the shorter way round
    }
};

const std::array<Parameter_descriptor, 1> hold_parameters{{
    // Should be several times the response time of the vehicle. A shorter one makes it overshoot.
    {"time-constant", Property_type::real64, Units::second, Property_value{4.0}, 0.1, 600.0},
}};

template <typename Axis>
class Hold_controller final : public Controller
{
public:
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{hold_parameters.data(), hold_parameters.size()};
    }
    Span<const HAL::Channel_descriptor> inputs() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{Axis::inputs.data(), Axis::inputs.size()};
    }
    Span<const HAL::Channel_descriptor> demands() const noexcept override
    {
        return Span<const HAL::Channel_descriptor>{Axis::demands.data(), Axis::demands.size()};
    }
    Status configure(const Parameter_set& parameters) override
    {
        const Result<float64> time_constant{parameters.get<float64>("time-constant")};
        time_constant_s_ = time_constant.is_ok() ? time_constant.value() : 1.0;
        return time_constant.status();
    }
    // Nothing to forget: each demand depends only on the present inputs.
    Status reset() noexcept override
    {
        return Status{};
    }
    Status update(const Time_point /*now*/,
                  const Duration /*step*/,
                  const Span<const Sample<float64>> inputs,
                  const Span<float64> demands) noexcept override
    {
        const bool is_usable{(inputs[0U].quality == Quality::valid) && (inputs[1U].quality == Quality::valid)};
        const float64 demand{is_usable ? (Axis::error(inputs[0U].value, inputs[1U].value) / time_constant_s_) : 0.0};
        demands[0U] = std::clamp(demand, Axis::demands[0U].minimum, Axis::demands[0U].maximum);
        return Status{};
    }

private:
    float64 time_constant_s_{1.0};
};

} // namespace

Status register_hold_controllers(Component_registry& registry)
{
    const Status status{register_controller(registry, "simulation.height-hold",
                                            [] { return std::make_unique<Hold_controller<Height_axis>>(); })};
    return status.is_ok() ? register_controller(registry, "simulation.heading-hold",
                                                [] { return std::make_unique<Hold_controller<Heading_axis>>(); })
                          : status;
}

} // namespace GAF::Simulation
