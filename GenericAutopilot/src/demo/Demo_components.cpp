// Demonstration components.
#include <GAF/core/Frames.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/demo/Demo_components.h>
#include <GAF/math/Rotation.h>

#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <system_error>

namespace GAF::Demo
{
namespace
{

constexpr float64 pi{3.14159265358979323846};
constexpr float64 ns_per_s{1.0e9};

constexpr float64 to_seconds(const Duration duration) noexcept
{
    return static_cast<float64>(duration.ns()) / ns_per_s;
}

template <typename Descriptor, std::size_t N>
Span<const Descriptor> view_of(const std::array<Descriptor, N>& descriptors) noexcept
{
    return Span<const Descriptor>{descriptors.data(), N};
}

// Keeps the first failure.
Status first_error(const std::initializer_list<Status> statuses) noexcept
{
    Status result{};
    for (const Status status : statuses)
    {
        result = result.is_ok() ? status : result;
    }
    return result;
}

// Copies a parameter to a member.
template <typename T>
Status load(const Parameter_set& parameters, const std::string_view name, T& target)
{
    const Result<T> value{parameters.get<T>(name)};
    if (value.is_ok())
    {
        target = value.value();
    }
    return value.status();
}

// Defaults for components without resources of their own.
class Simple_component : public Component
{
public:
    Status initialize() override
    {
        return Status{};
    }
    Status reset() noexcept override
    {
        report_ = Component_report{};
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
        return report_;
    }
    void shutdown() noexcept override
    {
    }

protected:
    void set_health(const Health health) noexcept
    {
        report_.health = health;
    }

private:
    Component_report report_{};
};

const std::array<Port_descriptor, 1> signal_input{{{"signal", Property_type::real64, Units::one, true}}};
const std::array<Port_descriptor, 1> signal_output{{{"signal", Property_type::real64, Units::one, true}}};
const std::array<Port_descriptor, 1> count_input{{{"count", Property_type::int64, Units::one, true}}};
const std::array<Port_descriptor, 1> count_output{{{"count", Property_type::int64, Units::one, true}}};

// ---- Signal generator ----

const std::array<Parameter_descriptor, 3> generator_parameters{{
    {"shape", Property_type::text, Units::one, {}, {}, {}}, // "sine" or "square"
    {"amplitude", Property_type::real64, Units::one, Property_value{1.0}, 0.0, 1.0e6},
    {"period", Property_type::real64, Units::second, Property_value{1.0}, 1.0e-3, 1.0e6},
}};

class Signal_generator final : public Simple_component
{
public:
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        Text shape{};
        const Status status{first_error({load(parameters, "shape", shape), load(parameters, "amplitude", amplitude_),
                                         load(parameters, "period", period_s_), ports.bind("signal", output_)})};
        is_square_ = (view(shape) == "square");
        const bool is_known{is_square_ || (view(shape) == "sine")};
        return is_known ? status : first_error({status, Status{Status_code::invalid_argument}});
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const float64 wave{std::sin(2.0 * pi * (to_seconds(context.now - Time_point{}) / period_s_))};
        const float64 square{(wave < 0.0) ? -1.0 : 1.0};
        return output_.write(amplitude_ * (is_square_ ? square : wave), context.now);
    }

private:
    Output_port<float64> output_{};
    float64 amplitude_{0.0};
    float64 period_s_{1.0};
    bool is_square_{false};
};

// ---- Low-pass filter ----

const std::array<Parameter_descriptor, 1> low_pass_parameters{{
    {"time-constant", Property_type::real64, Units::second, {}, 0.0, 1.0e6},
}};
const std::array<Port_descriptor, 1> smooth_output{{{"smooth", Property_type::real64, Units::one, true}}};

class Low_pass final : public Simple_component
{
public:
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        return first_error({load(parameters, "time-constant", time_constant_s_), ports.bind("signal", input_),
                            ports.bind("smooth", output_)});
    }
    Status reset() noexcept override
    {
        has_value_ = false;
        return Simple_component::reset();
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<float64> input{input_.read(context.now)};
        if (input.quality != Quality::valid)
        {
            // Say so, instead of passing off an old value as a new one.
            set_health(Health::degraded);
            output_.invalidate();
            return Status{};
        }
        set_health(Health::healthy);
        const float64 step_s{to_seconds(context.step)};
        value_ =
            has_value_ ? (value_ + ((input.value - value_) * (step_s / (time_constant_s_ + step_s)))) : input.value;
        has_value_ = true;
        return output_.write(value_, context.now);
    }

private:
    Input_port<float64> input_{};
    Output_port<float64> output_{};
    float64 time_constant_s_{0.0};
    float64 value_{0.0};
    bool has_value_{false};
};

// ---- Counter ----

class Counter final : public Simple_component
{
public:
    Status configure(const Parameter_set& /*parameters*/, Port_binder& ports) override
    {
        return ports.bind("count", output_);
    }
    Status reset() noexcept override
    {
        count_ = 0;
        return Simple_component::reset();
    }
    Status execute(const Execution_context& context) noexcept override
    {
        ++count_;
        return output_.write(count_, context.now);
    }

private:
    Output_port<std::int64_t> output_{};
    std::int64_t count_{0};
};

// ---- Fault injector ----

const std::array<Parameter_descriptor, 3> fault_parameters{{
    // "error" returns an error, "not-a-number" writes one, "silence" stops writing, and "degraded"
    // only reports it.
    {"fault", Property_type::text, Units::one, {}, {}, {}},
    {"start", Property_type::real64, Units::second, {}, 0.0, 1.0e6},
    {"duration", Property_type::real64, Units::second, Property_value{1.0e6}, 0.0, 1.0e6},
}};

class Fault_injector final : public Simple_component
{
public:
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        const Status status{first_error({load(parameters, "fault", fault_), load(parameters, "start", start_s_),
                                         load(parameters, "duration", duration_s_), ports.bind("signal", input_),
                                         ports.bind("signal", output_)})};
        const std::string_view fault{view(fault_)};
        const bool is_known{(fault == "error") || (fault == "not-a-number") || (fault == "silence") ||
                            (fault == "degraded")};
        return is_known ? status : first_error({status, Status{Status_code::invalid_argument}});
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const float64 now_s{to_seconds(context.now - Time_point{})};
        const bool is_active{(now_s >= start_s_) && (now_s < (start_s_ + duration_s_))};
        const std::string_view fault{is_active ? view(fault_) : std::string_view{"none"}};
        set_health((fault == "degraded") ? Health::degraded : Health::healthy);
        const Sample<float64> input{input_.read(context.now)};
        Status status{};
        if (fault == "error")
        {
            status = Status{Status_code::unavailable_data};
        }
        else if (fault == "not-a-number")
        {
            // The property rejects the value, becomes invalid, and records an event. That is the fault to
            // show, so the returned status is not treated as a failure of this component.
            static_cast<void>(output_.write(std::numeric_limits<float64>::quiet_NaN(), context.now));
        }
        else if ((fault != "silence") && (input.quality == Quality::valid))
        {
            status = output_.write(input.value, context.now);
        }
        else
        {
            // Silence, or nothing to pass on.
        }
        return status;
    }

private:
    Input_port<float64> input_{};
    Output_port<float64> output_{};
    Text fault_{};
    float64 start_s_{0.0};
    float64 duration_s_{0.0};
};

// ---- Sender and receiver ----

const std::array<Parameter_descriptor, 1> channel_parameters{{
    {"channel", Property_type::text, Units::one, {}, {}, {}}, // id from the communication file
}};

// Longest int64, its sign, and the end-of-message mark.
constexpr std::size_t message_capacity{21U};
constexpr char end_of_message{'\n'};

class Channel_component : public Simple_component
{
public:
    explicit Channel_component(HAL::Byte_channels& channels) : channels_{channels}
    {
    }

protected:
    Status find_channel(const Parameter_set& parameters)
    {
        Text id{};
        const Status status{load(parameters, "channel", id)};
        const auto found = channels_.find(view(id));
        channel_ = (found != channels_.end()) ? found->second.get() : nullptr;
        return first_error({status, (channel_ != nullptr) ? Status{} : Status{Status_code::not_found}});
    }
    HAL::Byte_channel& channel() noexcept
    {
        GAF_ASSERT(channel_ != nullptr); // configure() has succeeded
        return *channel_;
    }

private:
    HAL::Byte_channels& channels_;
    HAL::Byte_channel* channel_{nullptr};
};

class Sender final : public Channel_component
{
public:
    using Channel_component::Channel_component;
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        return first_error({find_channel(parameters), ports.bind("count", input_)});
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<std::int64_t> input{input_.read(context.now)};
        if (input.quality == Quality::valid)
        {
            std::array<char, message_capacity> message{};
            const std::to_chars_result written{
                std::to_chars(message.data(), &message.back(), input.value)}; // always fits
            *written.ptr = end_of_message;
            const std::size_t length{static_cast<std::size_t>(written.ptr - message.data()) + 1U};
            const Status sent{channel().try_send(Span<const char>{message.data(), length})};
            // A full channel loses this message, but a later one may succeed.
            set_health(sent.is_ok() ? Health::healthy : Health::degraded);
        }
        return Status{};
    }

private:
    Input_port<std::int64_t> input_{};
};

class Receiver final : public Channel_component
{
public:
    using Channel_component::Channel_component;
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        return first_error({find_channel(parameters), ports.bind("count", output_)});
    }
    Status reset() noexcept override
    {
        length_ = 0U;
        // Discard what an earlier run left behind.
        std::array<char, message_capacity> discarded{};
        Result<std::size_t> received{channel().try_receive(Span<char>{discarded.data(), discarded.size()})};
        while (received.is_ok() && (received.value() > 0U))
        {
            received = channel().try_receive(Span<char>{discarded.data(), discarded.size()});
        }
        return first_error({received.status(), Simple_component::reset()});
    }
    // Takes at most one message, so the time this needs has a limit.
    Status execute(const Execution_context& context) noexcept override
    {
        Status status{};
        bool is_done{false};
        while (!is_done && status.is_ok())
        {
            char byte{'\0'};
            const Result<std::size_t> received{channel().try_receive(Span<char>{&byte, 1U})};
            status = received.status();
            is_done = !received.is_ok() || (received.value() == 0U) || (byte == end_of_message);
            if (is_done && (byte == end_of_message))
            {
                status = publish(context.now);
            }
            else if (!is_done)
            {
                status = store(byte);
            }
            else
            {
                // Nothing more has arrived.
            }
        }
        return status;
    }

private:
    Status store(const char byte) noexcept
    {
        if (length_ == message_.size())
        {
            return Status{Status_code::capacity_exceeded};
        }
        message_[length_] = byte;
        ++length_;
        return Status{};
    }
    Status publish(const Time_point now) noexcept
    {
        const Result<Property_value> value{
            parse_value(Property_type::int64, std::string_view{message_.data(), length_})};
        length_ = 0U;
        return value.is_ok() ? output_.write(std::get<std::int64_t>(value.value()), now) : value.status();
    }

    Output_port<std::int64_t> output_{};
    std::array<char, message_capacity> message_{};
    std::size_t length_{0U};
};

// ---- Turntable ----

const std::array<Parameter_descriptor, 2> turntable_parameters{{
    {"angular-rate", Property_type::vector3, Units::radian_per_second, {}, -100.0, 100.0}, // about the body axes
    {"start", Property_type::attitude, Units::one, Property_value{Attitude_value{}}, {}, {}},
}};
const std::array<Port_descriptor, 2> turntable_outputs{{
    {"attitude", Property_type::attitude, Units::one, true},
    {"angular-rate", Property_type::vector3, Units::radian_per_second, false, Frames::body},
}};

class Turntable final : public Simple_component
{
public:
    Status configure(const Parameter_set& parameters, Port_binder& ports) override
    {
        Attitude_value start{};
        const Status status{
            first_error({load(parameters, "angular-rate", rate_rad_s_), load(parameters, "start", start),
                         ports.bind("attitude", attitude_), ports.bind("angular-rate", rate_output_)})};
        const Result<Attitude> converted{Math::from_value(start)};
        if (converted.is_ok())
        {
            start_ = converted.value();
        }
        return first_error({status, converted.status()});
    }
    Status execute(const Execution_context& context) noexcept override
    {
        // Computed from the total time, so that rounding errors do not add up.
        const float64 time_s{to_seconds(context.now - Time_point{})};
        const Result<Turn> turn{Turn::from_rate(Math::from_value(rate_rad_s_), time_s)};
        if (!turn.is_ok())
        {
            return turn.status();
        }
        const Status status{attitude_.write(Math::to_value(start_ * turn.value()), context.now)};
        return rate_output_.is_connected() ? first_error({status, rate_output_.write(rate_rad_s_, context.now)})
                                           : status;
    }

private:
    using Attitude = Math::Rotation<Math::NED_frame, Math::Body_frame>;
    using Turn = Math::Rotation<Math::Body_frame, Math::Body_frame>; // from the body now to the body at the start

    Output_port<Attitude_value> attitude_{};
    Output_port<Vector3_value> rate_output_{};
    Vector3_value rate_rad_s_{};
    Attitude start_{};
};

// ---- Body to north-east-down conversion ----

const std::array<Port_descriptor, 2> body_to_ned_inputs{{
    {"attitude", Property_type::attitude, Units::one, true},
    {"body", Property_type::vector3, Units::meter, true, Frames::body},
}};
const std::array<Port_descriptor, 1> body_to_ned_output{
    {{"ned", Property_type::vector3, Units::meter, true, Frames::ned}}};

class Body_to_ned final : public Simple_component
{
public:
    Status configure(const Parameter_set& /*parameters*/, Port_binder& ports) override
    {
        return first_error({ports.bind("attitude", attitude_), ports.bind("body", body_), ports.bind("ned", ned_)});
    }
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<Attitude_value> attitude{attitude_.read(context.now)};
        const Sample<Vector3_value> body{body_.read(context.now)};
        const bool is_valid{(attitude.quality == Quality::valid) && (body.quality == Quality::valid)};
        set_health(is_valid ? Health::healthy : Health::degraded);
        if (!is_valid)
        {
            ned_.invalidate();
            return Status{};
        }
        const Result<Math::Rotation<Math::NED_frame, Math::Body_frame>> rotation{Math::from_value(attitude.value)};
        return rotation.is_ok()
                   ? ned_.write(Math::to_value(rotation.value().transform(Math::from_value(body.value))), context.now)
                   : rotation.status();
    }

private:
    Input_port<Attitude_value> attitude_{};
    Input_port<Vector3_value> body_{};
    Output_port<Vector3_value> ned_{};
};

template <typename T>
std::unique_ptr<Component> create()
{
    return std::make_unique<T>();
}

} // namespace

Status register_demo_components(Component_registry& registry, HAL::Byte_channels& channels)
{
    return first_error({
        registry.add({"demo.signal-generator", view_of(generator_parameters), {}, view_of(signal_output)},
                     &create<Signal_generator>),
        registry.add({"demo.low-pass", view_of(low_pass_parameters), view_of(signal_input), view_of(smooth_output)},
                     &create<Low_pass>),
        registry.add({"demo.counter", {}, {}, view_of(count_output)}, &create<Counter>),
        registry.add({"demo.fault-injector", view_of(fault_parameters), view_of(signal_input), view_of(signal_output)},
                     &create<Fault_injector>),
        registry.add({"demo.sender", view_of(channel_parameters), view_of(count_input), {}},
                     [&channels] { return std::make_unique<Sender>(channels); }),
        registry.add({"demo.receiver", view_of(channel_parameters), {}, view_of(count_output)},
                     [&channels] { return std::make_unique<Receiver>(channels); }),
        registry.add({"demo.turntable", view_of(turntable_parameters), {}, view_of(turntable_outputs)},
                     &create<Turntable>),
        registry.add({"demo.body-to-ned", {}, view_of(body_to_ned_inputs), view_of(body_to_ned_output)},
                     &create<Body_to_ned>),
    });
}

} // namespace GAF::Demo
