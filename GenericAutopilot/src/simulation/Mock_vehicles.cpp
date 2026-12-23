// Mock vehicles, sensors, and controllers.
#include <GAF/components/Channel_ports.h>
#include <GAF/components/Hosts.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/simulation/Mock_vehicles.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>

namespace GAF::Simulation
{
namespace
{

using Channels = Span<const HAL::Channel_descriptor>;
constexpr float64 pi{3.14159265358979323846};
constexpr float64 ns_per_s{1.0e9};
constexpr float64 position_limit_m{10'000.0};

constexpr float64 to_seconds(const Duration duration) noexcept
{
    return static_cast<float64>(duration.ns()) / ns_per_s;
}

template <std::size_t N>
constexpr Channels view_of(const std::array<HAL::Channel_descriptor, N>& channels) noexcept
{
    return Channels{channels.data(), N};
}

float64 clamp_to(const HAL::Channel_descriptor& channel, const float64 value) noexcept
{
    return std::clamp(value, channel.minimum, channel.maximum);
}

// ---- Vehicles ----

const std::array<Parameter_descriptor, 1> vehicle_parameters{{
    {"response-time", Property_type::real64, Units::second, Property_value{0.5}, 0.0, 60.0},
}};

// The vehicles follow each demand with a delay, and integrate the result.
class Mock_vehicle : public Vehicle_adapter
{
public:
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{vehicle_parameters.data(), vehicle_parameters.size()};
    }
    Status configure(const Parameter_set& parameters) override
    {
        const Result<float64> response_time{parameters.get<float64>("response-time")};
        response_time_s_ = response_time.is_ok() ? response_time.value() : 0.0;
        return response_time.status();
    }

protected:
    // Without a valid demand the vehicle comes to rest.
    float64 follow(const float64 current, const Sample<float64>& demand, const float64 step_s) const noexcept
    {
        const float64 target{(demand.quality == Quality::valid) ? demand.value : 0.0};
        return current + ((target - current) * (step_s / (response_time_s_ + step_s)));
    }

private:
    float64 response_time_s_{0.0};
};

// A ground vehicle: moves only in the direction it faces.
constexpr std::array<HAL::Channel_descriptor, 2> rover_demands{{
    {"speed", Units::meter_per_second, -2.0, 5.0},
    {"turn-rate", Units::radian_per_second, -1.0, 1.0},
}};
constexpr std::array<HAL::Channel_descriptor, 4> rover_states{{
    {"north", Units::meter, -position_limit_m, position_limit_m},
    {"east", Units::meter, -position_limit_m, position_limit_m},
    {"heading", Units::radian, -pi, pi},
    {"speed", Units::meter_per_second, -2.0, 5.0},
}};

class Mock_rover final : public Mock_vehicle
{
public:
    Channels demands() const noexcept override
    {
        return view_of(rover_demands);
    }
    Channels states() const noexcept override
    {
        return view_of(rover_states);
    }
    Status reset() noexcept override
    {
        north_m_ = 0.0;
        east_m_ = 0.0;
        heading_rad_ = 0.0;
        speed_m_s_ = 0.0;
        turn_rate_rad_s_ = 0.0;
        return Status{};
    }
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        const float64 step_s{to_seconds(step)};
        speed_m_s_ = follow(speed_m_s_, demands[0U], step_s);
        turn_rate_rad_s_ = follow(turn_rate_rad_s_, demands[1U], step_s);
        heading_rad_ = std::remainder(heading_rad_ + (turn_rate_rad_s_ * step_s), 2.0 * pi);
        north_m_ += speed_m_s_ * std::cos(heading_rad_) * step_s;
        east_m_ += speed_m_s_ * std::sin(heading_rad_) * step_s;
        const std::array<float64, rover_states.size()> values{{north_m_, east_m_, heading_rad_, speed_m_s_}};
        for (std::size_t i{0U}; i < values.size(); ++i)
        {
            states[i] = clamp_to(rover_states[i], values[i]);
        }
        return Status{};
    }

private:
    float64 north_m_{0.0};
    float64 east_m_{0.0};
    float64 heading_rad_{0.0};
    float64 speed_m_s_{0.0};
    float64 turn_rate_rad_s_{0.0};
};

// An air vehicle: moves in three independent directions and cannot go below the ground.
constexpr std::array<HAL::Channel_descriptor, 3> multirotor_demands{{
    {"velocity-north", Units::meter_per_second, -10.0, 10.0},
    {"velocity-east", Units::meter_per_second, -10.0, 10.0},
    {"climb-rate", Units::meter_per_second, -3.0, 3.0},
}};
constexpr std::array<HAL::Channel_descriptor, 6> multirotor_states{{
    {"north", Units::meter, -position_limit_m, position_limit_m},
    {"east", Units::meter, -position_limit_m, position_limit_m},
    {"height", Units::meter, 0.0, 500.0},
    {"velocity-north", Units::meter_per_second, -10.0, 10.0},
    {"velocity-east", Units::meter_per_second, -10.0, 10.0},
    {"climb-rate", Units::meter_per_second, -3.0, 3.0},
}};

class Mock_multirotor final : public Mock_vehicle
{
public:
    Channels demands() const noexcept override
    {
        return view_of(multirotor_demands);
    }
    Channels states() const noexcept override
    {
        return view_of(multirotor_states);
    }
    Status reset() noexcept override
    {
        position_m_.fill(0.0);
        velocity_m_s_.fill(0.0);
        return Status{};
    }
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        const float64 step_s{to_seconds(step)};
        for (std::size_t axis{0U}; axis < position_m_.size(); ++axis)
        {
            velocity_m_s_[axis] = follow(velocity_m_s_[axis], demands[axis], step_s);
            position_m_[axis] = clamp_to(multirotor_states[axis], position_m_[axis] + (velocity_m_s_[axis] * step_s));
            states[axis] = position_m_[axis];
            states[axis + position_m_.size()] = velocity_m_s_[axis];
        }
        return Status{};
    }

private:
    std::array<float64, multirotor_demands.size()> position_m_{}; // north, east, height
    std::array<float64, multirotor_demands.size()> velocity_m_s_{};
};

// A boat: moves through water that itself moves, and can turn only while it moves through the water.
constexpr std::array<HAL::Channel_descriptor, 2> boat_demands{{
    {"speed", Units::meter_per_second, -1.0, 4.0}, // through the water
    {"turn-rate", Units::radian_per_second, -0.5, 0.5},
}};
constexpr std::array<HAL::Channel_descriptor, 6> boat_states{{
    {"north", Units::meter, -position_limit_m, position_limit_m},
    {"east", Units::meter, -position_limit_m, position_limit_m},
    {"heading", Units::radian, -pi, pi},
    {"speed", Units::meter_per_second, -1.0, 4.0},            // through the water
    {"velocity-north", Units::meter_per_second, -10.0, 10.0}, // over ground
    {"velocity-east", Units::meter_per_second, -10.0, 10.0},
}};
const std::array<Parameter_descriptor, 4> boat_parameters{{
    vehicle_parameters[0U],
    {"turning-radius", Property_type::real64, Units::meter, Property_value{8.0}, 0.1, 1000.0}, // the smallest possible
    {"current-north", Property_type::real64, Units::meter_per_second, Property_value{0.0}, -3.0, 3.0},
    {"current-east", Property_type::real64, Units::meter_per_second, Property_value{0.0}, -3.0, 3.0},
}};

class Mock_boat final : public Mock_vehicle
{
public:
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{boat_parameters.data(), boat_parameters.size()};
    }
    Channels demands() const noexcept override
    {
        return view_of(boat_demands);
    }
    Channels states() const noexcept override
    {
        return view_of(boat_states);
    }
    Status configure(const Parameter_set& parameters) override
    {
        const Result<float64> turning_radius{parameters.get<float64>("turning-radius")};
        const Result<float64> current_north{parameters.get<float64>("current-north")};
        const Result<float64> current_east{parameters.get<float64>("current-east")};
        if (!turning_radius.is_ok() || !current_north.is_ok() || !current_east.is_ok())
        {
            return Status{Status_code::not_found};
        }
        turning_radius_m_ = turning_radius.value();
        current_north_m_s_ = current_north.value();
        current_east_m_s_ = current_east.value();
        return Mock_vehicle::configure(parameters);
    }
    Status reset() noexcept override
    {
        north_m_ = 0.0;
        east_m_ = 0.0;
        heading_rad_ = 0.0;
        speed_m_s_ = 0.0;
        turn_rate_rad_s_ = 0.0;
        return Status{};
    }
    // Without valid demands the boat comes to rest in the water, and still drifts with the current.
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        const float64 step_s{to_seconds(step)};
        speed_m_s_ = follow(speed_m_s_, demands[0U], step_s);
        const float64 largest_turn_rate{std::abs(speed_m_s_) / turning_radius_m_};
        turn_rate_rad_s_ =
            std::clamp(follow(turn_rate_rad_s_, demands[1U], step_s), -largest_turn_rate, largest_turn_rate);
        heading_rad_ = std::remainder(heading_rad_ + (turn_rate_rad_s_ * step_s), 2.0 * pi);
        const float64 velocity_north{(speed_m_s_ * std::cos(heading_rad_)) + current_north_m_s_};
        const float64 velocity_east{(speed_m_s_ * std::sin(heading_rad_)) + current_east_m_s_};
        north_m_ += velocity_north * step_s;
        east_m_ += velocity_east * step_s;
        const std::array<float64, boat_states.size()> values{
            {north_m_, east_m_, heading_rad_, speed_m_s_, velocity_north, velocity_east}};
        for (std::size_t i{0U}; i < values.size(); ++i)
        {
            states[i] = clamp_to(boat_states[i], values[i]);
        }
        return Status{};
    }

private:
    float64 turning_radius_m_{1.0};
    float64 current_north_m_s_{0.0};
    float64 current_east_m_s_{0.0};
    float64 north_m_{0.0};
    float64 east_m_{0.0};
    float64 heading_rad_{0.0};
    float64 speed_m_s_{0.0};
    float64 turn_rate_rad_s_{0.0};
};

// A helicopter: its demands are relative to its own axes, and it stays where it is until its rotor is up to
// speed and lifts it off the ground.
constexpr float64 helicopter_ceiling_m{500.0};
constexpr std::array<HAL::Channel_descriptor, 4> helicopter_demands{{
    {"speed-forward", Units::meter_per_second, -5.0, 20.0},
    {"speed-right", Units::meter_per_second, -5.0, 5.0},
    {"climb-rate", Units::meter_per_second, -3.0, 4.0},
    {"turn-rate", Units::radian_per_second, -0.5, 0.5},
}};
constexpr std::array<HAL::Channel_descriptor, 8> helicopter_states{{
    {"north", Units::meter, -position_limit_m, position_limit_m},
    {"east", Units::meter, -position_limit_m, position_limit_m},
    {"height", Units::meter, 0.0, helicopter_ceiling_m},
    {"heading", Units::radian, -pi, pi},
    {"velocity-north", Units::meter_per_second, -25.0, 25.0},
    {"velocity-east", Units::meter_per_second, -25.0, 25.0},
    {"climb-rate", Units::meter_per_second, -3.0, 4.0},
    {"rotor-speed", Units::one, 0.0, 1.0}, // as a fraction of the speed needed to fly
}};
const std::array<Parameter_descriptor, 2> helicopter_parameters{{
    vehicle_parameters[0U],
    {"spin-up-time", Property_type::real64, Units::second, Property_value{10.0}, 0.1, 600.0},
}};

class Mock_helicopter final : public Mock_vehicle
{
public:
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{helicopter_parameters.data(), helicopter_parameters.size()};
    }
    Channels demands() const noexcept override
    {
        return view_of(helicopter_demands);
    }
    Channels states() const noexcept override
    {
        return view_of(helicopter_states);
    }
    Status configure(const Parameter_set& parameters) override
    {
        const Result<float64> spin_up_time{parameters.get<float64>("spin-up-time")};
        if (!spin_up_time.is_ok())
        {
            return spin_up_time.status();
        }
        spin_up_time_s_ = spin_up_time.value();
        return Mock_vehicle::configure(parameters);
    }
    Status reset() noexcept override
    {
        motion_ = Motion{};
        return Status{};
    }
    // The rotor starts by itself and never stops. Without valid demands the helicopter hovers where it is.
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        const float64 step_s{to_seconds(step)};
        motion_.rotor_speed = std::min(motion_.rotor_speed + (step_s / spin_up_time_s_), 1.0);
        if (motion_.rotor_speed >= 1.0)
        {
            fly(demands, step_s);
        }
        const float64 north_part{std::cos(motion_.heading_rad)};
        const float64 east_part{std::sin(motion_.heading_rad)};
        const float64 velocity_north{(motion_.forward_m_s * north_part) - (motion_.right_m_s * east_part)};
        const float64 velocity_east{(motion_.forward_m_s * east_part) + (motion_.right_m_s * north_part)};
        motion_.north_m += velocity_north * step_s;
        motion_.east_m += velocity_east * step_s;
        const std::array<float64, helicopter_states.size()> values{{motion_.north_m, motion_.east_m, motion_.height_m,
                                                                    motion_.heading_rad, velocity_north, velocity_east,
                                                                    motion_.climb_m_s, motion_.rotor_speed}};
        for (std::size_t i{0U}; i < values.size(); ++i)
        {
            states[i] = clamp_to(helicopter_states[i], values[i]);
        }
        return Status{};
    }

private:
    struct Motion
    {
        float64 north_m{0.0};
        float64 east_m{0.0};
        float64 height_m{0.0};
        float64 heading_rad{0.0};
        float64 forward_m_s{0.0};
        float64 right_m_s{0.0};
        float64 climb_m_s{0.0};
        float64 turn_rate_rad_s{0.0};
        float64 rotor_speed{0.0};
    };

    void fly(const Span<const Sample<float64>> demands, const float64 step_s) noexcept
    {
        motion_.climb_m_s = follow(motion_.climb_m_s, demands[2U], step_s);
        const float64 height{motion_.height_m + (motion_.climb_m_s * step_s)};
        motion_.height_m = std::clamp(height, 0.0, helicopter_ceiling_m);
        if ((height <= 0.0) || (height >= helicopter_ceiling_m))
        {
            motion_.climb_m_s = 0.0;
        }
        if (motion_.height_m > 0.0)
        {
            motion_.forward_m_s = follow(motion_.forward_m_s, demands[0U], step_s);
            motion_.right_m_s = follow(motion_.right_m_s, demands[1U], step_s);
            motion_.turn_rate_rad_s = follow(motion_.turn_rate_rad_s, demands[3U], step_s);
        }
        else
        {
            // On the ground it neither slides nor turns.
            motion_.forward_m_s = 0.0;
            motion_.right_m_s = 0.0;
            motion_.turn_rate_rad_s = 0.0;
        }
        motion_.heading_rad = std::remainder(motion_.heading_rad + (motion_.turn_rate_rad_s * step_s), 2.0 * pi);
    }

    float64 spin_up_time_s_{1.0};
    Motion motion_{};
};

// ---- Controller ----

const std::array<Parameter_descriptor, 2> controller_parameters{{
    {"period", Property_type::real64, Units::second, Property_value{20.0}, 0.1, 3600.0},
    {"amplitude", Property_type::real64, Units::one, Property_value{0.5}, 0.0, 1.0}, // fraction of the range
}};

class Mock_controller final : public Controller
{
public:
    Mock_controller(const Channels inputs, const Channels demands) : inputs_{inputs}, demands_{demands}
    {
    }
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return Span<const Parameter_descriptor>{controller_parameters.data(), controller_parameters.size()};
    }
    Channels inputs() const noexcept override
    {
        return inputs_;
    }
    Channels demands() const noexcept override
    {
        return demands_;
    }
    Status configure(const Parameter_set& parameters) override
    {
        const Result<float64> period{parameters.get<float64>("period")};
        const Result<float64> amplitude{parameters.get<float64>("amplitude")};
        if (!period.is_ok() || !amplitude.is_ok())
        {
            return Status{Status_code::not_found};
        }
        period_s_ = period.value();
        amplitude_ = amplitude.value();
        return Status{};
    }
    Status reset() noexcept override
    {
        return Status{};
    }
    Status update(const Time_point now,
                  const Duration /*step*/,
                  const Span<const Sample<float64>> inputs,
                  const Span<float64> demands) noexcept override
    {
        const bool inputs_are_valid{std::all_of(inputs.begin(), inputs.end(), [](const Sample<float64>& input)
                                                { return input.quality == Quality::valid; })};
        const float64 angle{2.0 * pi * (to_seconds(now - Time_point{}) / period_s_)};
        for (std::size_t i{0U}; i < demands.size(); ++i)
        {
            // A different phase for each demand, so that they can be told apart in a plot.
            const float64 wave{std::sin(angle + static_cast<float64>(i))};
            const float64 limit{(wave < 0.0) ? -demands_[i].minimum : demands_[i].maximum};
            demands[i] = clamp_to(demands_[i], inputs_are_valid ? (wave * amplitude_ * limit) : 0.0);
        }
        return Status{};
    }

private:
    Channels inputs_;
    Channels demands_;
    float64 period_s_{1.0};
    float64 amplitude_{0.0};
};

// ---- Sensor ----

constexpr float64 largest_int32{2147483647.0};
const std::array<Parameter_descriptor, 4> sensor_parameters{{
    // Largest random error and constant error, as fractions of each channel's range.
    {"noise", Property_type::real64, Units::one, Property_value{0.0}, 0.0, 1.0},
    {"bias", Property_type::real64, Units::one, Property_value{0.0}, -1.0, 1.0},
    {"seed", Property_type::int32, Units::one, Property_value{std::int32_t{1}}, 1.0, largest_int32},
    // Every n-th measurement is missing. Zero means none are.
    {"dropout-interval", Property_type::int32, Units::one, Property_value{std::int32_t{0}}, 0.0, largest_int32},
}};

class Mock_sensor final : public Component
{
public:
    explicit Mock_sensor(const Channels channels) : channels_{channels}
    {
    }
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        const Result<float64> noise{parameters.get<float64>("noise")};
        const Result<float64> bias{parameters.get<float64>("bias")};
        const Result<std::int32_t> seed{parameters.get<std::int32_t>("seed")};
        const Result<std::int32_t> dropout_interval{parameters.get<std::int32_t>("dropout-interval")};
        if (!noise.is_ok() || !bias.is_ok() || !seed.is_ok() || !dropout_interval.is_ok())
        {
            return Status{Status_code::not_found};
        }
        noise_ = noise.value();
        bias_ = bias.value();
        seed_ = seed.value();
        dropout_interval_ = dropout_interval.value();
        const Status status{inputs_.bind(channels_, ports)};
        return status.is_ok() ? outputs_.bind(channels_, ports) : status;
    }
    Status initialize() override
    {
        return reset();
    }
    Status reset() noexcept override
    {
        // The standard fixes this engine's sequence. It does not fix that of its distributions, so none
        // is used.
        generator_.seed(static_cast<std::uint32_t>(seed_));
        measurements_ = 0;
        return Status{};
    }
    Status enable() noexcept override
    {
        return Status{};
    }
    Status execute(const Execution_context& context) noexcept override
    {
        ++measurements_;
        const bool is_missing{(dropout_interval_ > 0) && ((measurements_ % dropout_interval_) == 0)};
        const Span<const Sample<float64>> truth{inputs_.read(context.now)};
        const Span<Sample<float64>> measured{outputs_.samples()};
        for (std::size_t i{0U}; i < truth.size(); ++i)
        {
            const HAL::Channel_descriptor& channel{channels_[i]};
            const float64 error{((bias_ + (noise_ * next_random())) * (channel.maximum - channel.minimum))};
            measured[i] = truth[i];
            measured[i].value = clamp_to(channel, truth[i].value + error);
            measured[i].quality = is_missing ? Quality::invalid : truth[i].quality;
        }
        return outputs_.write();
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
    // Uniform between -1 and 1.
    float64 next_random() noexcept
    {
        constexpr float64 span{static_cast<float64>(std::minstd_rand::max() - std::minstd_rand::min())};
        const float64 fraction{static_cast<float64>(generator_() - std::minstd_rand::min()) / span};
        return (2.0 * fraction) - 1.0;
    }

    Channels channels_;
    Channel_inputs inputs_{};
    Channel_outputs outputs_{};
    // NOLINTNEXTLINE(cert-msc32-c,cert-msc51-cpp): a predictable sequence is the purpose; reset() seeds it
    std::minstd_rand generator_{};
    float64 noise_{0.0};
    float64 bias_{0.0};
    std::int32_t seed_{1};
    std::int32_t dropout_interval_{0};
    std::int64_t measurements_{0};
};

template <typename Vehicle>
Status register_mock_vehicle(Component_registry& registry,
                             const std::string& type_name,
                             const Channels demands,
                             const Channels states)
{
    Status status{register_vehicle(registry, type_name, [] { return std::make_unique<Vehicle>(); })};
    if (status.is_ok())
    {
        status = register_mock_sensor(registry, type_name + "-sensor", states);
    }
    return status.is_ok() ? register_mock_controller(registry, type_name + "-controller", states, demands) : status;
}

bool all_scalar(const Channels channels) noexcept
{
    return std::all_of(channels.begin(), channels.end(),
                       [](const HAL::Channel_descriptor& channel) { return channel.type == Property_type::real64; });
}

} // namespace

Status register_mock_controller(Component_registry& registry,
                                const std::string& type_name,
                                const Channels inputs,
                                const Channels demands)
{
    if (!all_scalar(inputs) || !all_scalar(demands))
    {
        return Status{Status_code::invalid_argument};
    }
    return register_controller(registry, type_name,
                               [inputs, demands] { return std::make_unique<Mock_controller>(inputs, demands); });
}

Status register_mock_sensor(Component_registry& registry, const std::string& type_name, const Channels channels)
{
    if (!all_scalar(channels))
    {
        return Status{Status_code::invalid_argument};
    }
    const std::vector<Port_descriptor> inputs{ports_for(channels, true)};
    const std::vector<Port_descriptor> outputs{ports_for(channels, false)};
    return registry.add({type_name,
                         Span<const Parameter_descriptor>{sensor_parameters.data(), sensor_parameters.size()},
                         Span<const Port_descriptor>{inputs.data(), inputs.size()},
                         Span<const Port_descriptor>{outputs.data(), outputs.size()}},
                        [channels] { return std::make_unique<Mock_sensor>(channels); });
}

Status register_mock_vehicles(Component_registry& registry)
{
    Status status{
        register_mock_vehicle<Mock_rover>(registry, "mock.rover", view_of(rover_demands), view_of(rover_states))};
    if (status.is_ok())
    {
        status = register_mock_vehicle<Mock_multirotor>(registry, "mock.multirotor", view_of(multirotor_demands),
                                                        view_of(multirotor_states));
    }
    if (status.is_ok())
    {
        status = register_mock_vehicle<Mock_boat>(registry, "mock.boat", view_of(boat_demands), view_of(boat_states));
    }
    return status.is_ok() ? register_mock_vehicle<Mock_helicopter>(
                                registry, "mock.helicopter", view_of(helicopter_demands), view_of(helicopter_states))
                          : status;
}

} // namespace GAF::Simulation
