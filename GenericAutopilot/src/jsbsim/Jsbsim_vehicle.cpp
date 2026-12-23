// Vehicle_adapter around JSBSim. Works in SI units outside and in JSBSim's units (feet) inside.
// Deviations: DEV-16 (AV Rule 208), exceptions are caught here because JSBSim throws them. DEV-17 (AV Rule
// 206), JSBSim allocates memory in every step.
#include <GAF/components/Hosts.h>
#include <GAF/core/Assertion.h>
#include <GAF/core/Frames.h>
#include <GAF/core/Unit_constants.h>
#include <GAF/jsbsim/Jsbsim_vehicle.h>
#include <GAF/math/Geodesy.h>

#include <FGFDMExec.h>
#include <initialization/FGInitialCondition.h>
#include <input_output/FGLog.h>
#include <models/FGAuxiliary.h>
#include <models/FGFCS.h>
#include <models/FGPropagate.h>
#include <models/FGPropulsion.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <utility>

namespace GAF::Jsbsim
{
namespace
{

constexpr float64 pi{3.14159265358979323846};
constexpr float64 meters_per_foot{0.3048};
constexpr std::int64_t ns_per_s{1'000'000'000};
constexpr float64 distance_limit_m{1.0e7};

const std::array<Parameter_descriptor, 7> airplane_parameters{{
    {"aircraft", Property_type::text, Units::one, {}, {}, {}}, // name of a JSBSim aircraft
    // Steps per second inside JSBSim. The component's rate must divide it.
    {"physics-rate", Property_type::int32, Units::one, Property_value{std::int32_t{100}}, 50.0, 10'000.0},
    {"height", Property_type::real64, Units::meter, Property_value{1000.0}, 0.0, 20'000.0},
    {"airspeed", Property_type::real64, Units::meter_per_second, Property_value{50.0}, 0.0, 500.0},
    {"heading", Property_type::real64, Units::radian, Property_value{0.0}, -pi, 2.0 * pi},
    {"latitude", Property_type::real64, Units::radian, Property_value{0.0}, -1.5, 1.5},
    {"longitude", Property_type::real64, Units::radian, Property_value{0.0}, -pi, pi},
}};

// Positions of the controls, as fractions of their travel. The signs are JSBSim's.
constexpr std::array<HAL::Channel_descriptor, 4> airplane_demands{{
    {"aileron", Units::one, -1.0, 1.0},  // positive rolls right
    {"elevator", Units::one, -1.0, 1.0}, // positive lowers the nose
    {"rudder", Units::one, -1.0, 1.0},   // positive turns the nose left
    {"throttle", Units::one, 0.0, 1.0},  // all engines
}};
constexpr std::array<HAL::Channel_descriptor, 17> airplane_states{{
    {"north", Units::meter, -distance_limit_m, distance_limit_m}, // from the start, in its horizontal plane
    {"east", Units::meter, -distance_limit_m, distance_limit_m},
    {"height", Units::meter, -1000.0, 100'000.0}, // above the WGS84 ellipsoid
    {"latitude", Units::radian, -pi / 2.0, pi / 2.0},
    {"longitude", Units::radian, -pi, pi},
    {"roll", Units::radian, -pi, pi},
    {"pitch", Units::radian, -pi / 2.0, pi / 2.0},
    {"heading", Units::radian, 0.0, 2.0 * pi},
    {"roll-rate", Units::radian_per_second, -100.0, 100.0},
    {"pitch-rate", Units::radian_per_second, -100.0, 100.0},
    {"yaw-rate", Units::radian_per_second, -100.0, 100.0},
    {"airspeed", Units::meter_per_second, 0.0, 1000.0},
    {"climb-rate", Units::meter_per_second, -1000.0, 1000.0},
    // The same data as vectors. Position is in north-east-down coordinates at the start, the velocity over
    // ground in those at the airplane, and the angular rate about the body axes.
    {"position", Units::meter, -distance_limit_m, distance_limit_m, Property_type::vector3, Frames::ned},
    {"velocity", Units::meter_per_second, -1000.0, 1000.0, Property_type::vector3, Frames::ned},
    {"attitude", Units::one, 0.0, 0.0, Property_type::attitude},
    {"angular-rate", Units::radian_per_second, -100.0, 100.0, Property_type::vector3, Frames::body},
}};
constexpr std::size_t state_count{26U}; // numbers in all states together

template <typename T, std::size_t N>
constexpr Span<const T> view_of(const std::array<T, N>& items) noexcept
{
    return Span<const T>{items.data(), N};
}

// Passes complete messages of severity warning or higher to the sink.
class Logger final : public JSBSim::FGLogger
{
public:
    explicit Logger(Message_sink sink) : sink_{std::move(sink)}
    {
    }
    void Message(const std::string& message) override
    {
        text_ += message;
    }
    void Flush() override
    {
        const bool is_important{log_level >= JSBSim::LogLevel::WARN};
        const std::size_t first{text_.find_first_not_of(" \n")};
        if (is_important && (first != std::string::npos) && sink_)
        {
            sink_("JSBSim: " + text_.substr(first, text_.find_last_not_of(" \n") - first + 1U));
        }
        text_.clear();
    }

private:
    Message_sink sink_;
    std::string text_{};
};

// JSBSim has one logger per thread. Installs ours for one operation, so that it never outlives its sink.
class Logger_scope
{
public:
    explicit Logger_scope(const JSBSim::FGLogger_ptr& logger) : previous_{JSBSim::GetLogger()}
    {
        JSBSim::SetLogger(logger);
    }
    ~Logger_scope()
    {
        JSBSim::SetLogger(previous_);
    }
    Logger_scope(const Logger_scope&) = delete;
    Logger_scope& operator=(const Logger_scope&) = delete;

private:
    JSBSim::FGLogger_ptr previous_;
};

// Turns every exception into a status, since none may reach the framework.
template <typename Action>
Status contain(const Message_sink& messages, const Action action) noexcept
{
    std::string problem{};
    try
    {
        return action();
    }
    catch (const std::exception& error)
    {
        problem = error.what();
    }
    catch (const std::string& error)
    {
        problem = error;
    }
    catch (...)
    {
        problem = "unknown exception";
    }
    if (messages)
    {
        messages("JSBSim failed: " + problem);
    }
    return Status{Status_code::component_fault};
}

// A name, not a path, so that configuration cannot reach files outside the data directory.
bool is_aircraft_name(const std::string_view name) noexcept
{
    const auto is_allowed = [](const char letter)
    {
        return ((letter >= 'a') && (letter <= 'z')) || ((letter >= 'A') && (letter <= 'Z')) ||
               ((letter >= '0') && (letter <= '9')) || (letter == '-') || (letter == '_');
    };
    return !name.empty() && std::all_of(name.begin(), name.end(), is_allowed);
}

struct Start
{
    std::string aircraft{};
    std::int32_t physics_rate_hz{0};
    Math::Geodetic_position position{};
    float64 airspeed_m_s{0.0};
    float64 heading_rad{0.0};
};

class Airplane final : public Vehicle_adapter
{
public:
    Airplane(std::string data_directory, Message_sink messages)
        : data_directory_{std::move(data_directory)}, messages_{std::move(messages)},
          logger_{std::make_shared<Logger>(messages_)}
    {
    }
    Span<const Parameter_descriptor> parameters() const noexcept override
    {
        return view_of(airplane_parameters);
    }
    Span<const HAL::Channel_descriptor> demands() const noexcept override
    {
        return view_of(airplane_demands);
    }
    Span<const HAL::Channel_descriptor> states() const noexcept override
    {
        return view_of(airplane_states);
    }
    Status configure(const Parameter_set& values) override
    {
        const Text aircraft{values.get<Text>("aircraft").value()};
        start_.aircraft = std::string{view(aircraft)};
        start_.physics_rate_hz = values.get<std::int32_t>("physics-rate").value();
        start_.position = {values.get<float64>("latitude").value(), values.get<float64>("longitude").value(),
                           values.get<float64>("height").value()};
        start_.airspeed_m_s = values.get<float64>("airspeed").value();
        start_.heading_rad = values.get<float64>("heading").value();
        if (!is_aircraft_name(start_.aircraft))
        {
            return Status{Status_code::invalid_argument};
        }
        const Result<Math::Vector3> origin{Math::to_ecef(start_.position)};
        const Result<Math::Rotation<Math::NED_frame, Math::ECEF_frame>> rotation{Math::ned_from_ecef(start_.position)};
        if (!origin.is_ok() || !rotation.is_ok())
        {
            return Status{Status_code::invalid_argument};
        }
        origin_ecef_m_ = origin.value();
        ned_from_ecef_ = rotation.value();
        return contain(messages_, [this] { return load(); }); // finds problems before the system starts
    }
    // Loads the aircraft again. JSBSim's own reset leaves some aircraft in a slightly different state, so
    // the second run would not repeat the first.
    Status reset() noexcept override
    {
        return contain(messages_, [this] { return load(); });
    }
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        return contain(messages_, [this, step, demands, states] { return advance(step, demands, states); });
    }

private:
    Status load()
    {
        const Logger_scope scope{logger_};
        model_ = std::make_unique<JSBSim::FGFDMExec>();
        if (model_->GetPropertyValue("simulation/disperse") > 0.0)
        {
            if (messages_)
            {
                messages_("JSBSIM_DISPERSE is set. It makes every run different, so it is not allowed.");
            }
            return Status{Status_code::invalid_state};
        }
        model_->SetDebugLevel(0);
        // Filters inside the aircraft are computed for this step size while loading.
        model_->Setdt(1.0 / static_cast<float64>(start_.physics_rate_hz));
        model_->SetRootDir(SGPath{data_directory_});
        model_->SetAircraftPath(SGPath{"aircraft"});
        model_->SetEnginePath(SGPath{"engine"});
        model_->SetSystemsPath(SGPath{"systems"});
        if (!model_->LoadModel(start_.aircraft))
        {
            return Status{Status_code::not_found};
        }
        model_->DisableOutput(); // the framework records the run

        JSBSim::FGInitialCondition& initial{*model_->GetIC()};
        initial.SetGeodLatitudeRadIC(start_.position.latitude_rad);
        initial.SetLongitudeRadIC(start_.position.longitude_rad);
        initial.SetAltitudeASLFtIC(start_.position.height_m / meters_per_foot);
        initial.SetPsiRadIC(start_.heading_rad);
        initial.SetVtrueFpsIC(start_.airspeed_m_s / meters_per_foot);
        if (!model_->RunIC())
        {
            return Status{Status_code::invalid_configuration};
        }
        model_->GetPropulsion()->InitRunning(-1); // all engines
        return Status{};
    }

    Status advance(const Duration step, const Span<const Sample<float64>> demands, const Span<float64> states)
    {
        // The step may be up to 1 ns short, because tick times are whole nanoseconds.
        const std::int64_t rate{start_.physics_rate_hz};
        const std::int64_t substeps{((step.ns() * rate) + (ns_per_s / 2)) / ns_per_s};
        if ((substeps < 1) || (std::abs((step.ns() * rate) - (substeps * ns_per_s)) > rate))
        {
            if (messages_)
            {
                messages_("The rate of the component must divide its physics-rate of " + std::to_string(rate) + " Hz.");
            }
            return Status{Status_code::invalid_configuration};
        }
        const Logger_scope scope{logger_};
        JSBSim::FGFCS& controls{*model_->GetFCS()};
        // Without a valid demand a control returns to its neutral position, and the engines idle.
        const auto demand = [&demands](const std::size_t index)
        {
            return (demands[index].quality == Quality::valid) ? demands[index].value : 0.0;
        };
        controls.SetDaCmd(demand(0U));
        controls.SetDeCmd(demand(1U));
        controls.SetDrCmd(demand(2U));
        controls.SetThrottleCmd(-1, demand(3U)); // all engines
        bool is_running{true};
        for (std::int64_t i{0}; (i < substeps) && is_running; ++i)
        {
            is_running = model_->Run();
        }
        return is_running ? read(states) : Status{Status_code::end_of_data};
    }

    Status read(const Span<float64> states) const
    {
        const JSBSim::FGPropagate& motion{*model_->GetPropagate()};
        const Math::Geodetic_position position{motion.GetGeodLatitudeRad(), motion.GetLongitude(),
                                               motion.GetGeodeticAltitude() * meters_per_foot};
        const Result<Math::Vector3> ecef_m{Math::to_ecef(position)};
        const Result<Math::Rotation<Math::NED_frame, Math::Body_frame>> attitude{
            Math::Rotation<Math::NED_frame, Math::Body_frame>::from_yaw_pitch_roll(
                motion.GetEuler(3), motion.GetEuler(2), motion.GetEuler(1))};
        if (!ecef_m.is_ok() || !attitude.is_ok())
        {
            return Status{Status_code::not_finite};
        }
        const Attitude_value quaternion{Math::to_value(attitude.value())};
        const Math::Vector3 moved_m{ned_from_ecef_.transform(ecef_m.value() - origin_ecef_m_)};
        const std::array<float64, state_count> values{{
            moved_m.x(),
            moved_m.y(),
            position.height_m,
            position.latitude_rad,
            position.longitude_rad,
            motion.GetEuler(1),
            motion.GetEuler(2),
            motion.GetEuler(3),
            motion.GetPQR(1),
            motion.GetPQR(2),
            motion.GetPQR(3),
            model_->GetAuxiliary()->GetVt() * meters_per_foot,
            motion.Gethdot() * meters_per_foot,
            moved_m.x(),
            moved_m.y(),
            moved_m.z(),
            motion.GetVel(1) * meters_per_foot,
            motion.GetVel(2) * meters_per_foot,
            motion.GetVel(3) * meters_per_foot,
            quaternion.w,
            quaternion.x,
            quaternion.y,
            quaternion.z,
            motion.GetPQR(1),
            motion.GetPQR(2),
            motion.GetPQR(3),
        }};
        GAF_ASSERT(states.size() == values.size());
        std::copy(values.begin(), values.end(), states.begin());
        return Status{};
    }

    std::string data_directory_;
    Message_sink messages_;
    JSBSim::FGLogger_ptr logger_;
    Start start_{};
    Math::Vector3 origin_ecef_m_{Math::Vector3::Zero()};
    Math::Rotation<Math::NED_frame, Math::ECEF_frame> ned_from_ecef_{};
    std::unique_ptr<JSBSim::FGFDMExec> model_{};
};

} // namespace

Status register_airplane(Component_registry& registry, const std::string& data_directory, Message_sink messages)
{
    return register_vehicle(registry, "jsbsim.airplane", [data_directory, messages = std::move(messages)]
                            { return std::make_unique<Airplane>(data_directory, messages); });
}

} // namespace GAF::Jsbsim
