// System lifecycle and main loop.
#include <GAF/configuration/Configuration_snapshot.h>
#include <GAF/core/Assertion.h>
#include <GAF/runtime/Run_summary.h>
#include <GAF/runtime/System.h>

#include <utility>

namespace GAF
{

struct System::Parts
{
    explicit Parts(const Diagnostics_description& diagnostics)
        : events{static_cast<std::size_t>(diagnostics.event_queue_capacity)},
          properties{events, static_cast<std::size_t>(diagnostics.external_write_capacity)},
          components{properties, events}, max_overruns{diagnostics.max_deadline_overruns}
    {
    }
    Event_queue events;
    Property_store properties;
    Component_manager components;
    std::unique_ptr<Execution_engine> engine{};
    std::unique_ptr<Run_log> log{}; // null if nothing is logged
    Status summary_status{};
    bool has_reported_log_failure{false};
    std::int64_t configured_ticks{0};
    std::int64_t max_overruns;
    bool is_wall_clock{false};
    Output_port<float64> time{};
    Output_port<std::int64_t> tick{};
    Output_port<std::uint32_t> status{};
    Output_port<std::int64_t> error_count{};
};

System::System(const Services& services) : services_{services}
{
}

System::~System()
{
    shut_down();
}

void System::add_sink(HAL::Diagnostic_sink& sink)
{
    sinks_.push_back(&sink);
}

Status System::configure(const System_description& description,
                         const Component_registry& registry,
                         Configuration_report& report)
{
    if (state_ != System_state::created)
    {
        return reject(System_state::configured);
    }
    Status status{validate(description, registry.catalog(), report)};
    if (status.is_ok())
    {
        status = create_parts(description, registry, report);
    }
    return status.is_ok() ? enter(System_state::configured) : fail(status);
}

Status System::create_parts(const System_description& description,
                            const Component_registry& registry,
                            Configuration_report& report)
{
    parts_ = std::make_unique<Parts>(description.diagnostics);
    parts_->configured_ticks = ticks_within(description.simulation.duration, description.base_rate_hz);
    parts_->is_wall_clock = (description.simulation.clock == Clock_mode::wall_clock);
    Property_store& properties{parts_->properties};
    // validate() has checked every definition, so a failure here is a defect in the framework.
    for (const Property_definition& definition : framework_properties(description))
    {
        const Status defined{properties.define(definition)};
        GAF_ASSERT(defined.is_ok());
    }
    for (const Property_declaration& declaration : description.properties)
    {
        const Status defined{properties.define(declaration.definition)};
        GAF_ASSERT(defined.is_ok());
    }
    const Status sealed{properties.seal()};
    GAF_ASSERT(sealed.is_ok());
    parts_->time = properties.claim_output<float64>("/simulation/time", find_unit("s").value(), framework_id).value();
    parts_->tick = properties.claim_output<std::int64_t>("/simulation/tick", Unit{}, framework_id).value();
    parts_->status = properties.claim_output<std::uint32_t>("/simulation/status", Unit{}, framework_id).value();
    parts_->error_count =
        properties.claim_output<std::int64_t>("/diagnostics/error-count", Unit{}, framework_id).value();

    Result<Execution_plan> plan{build_plan(description, report)};
    if (!plan.is_ok())
    {
        return plan.status();
    }
    const Status configured{parts_->components.configure(description, registry, report)};
    if (configured.is_ok())
    {
        parts_->engine = std::make_unique<Execution_engine>(std::move(plan.value()), parts_->components,
                                                            services_.stopwatch, parts_->events);
        const Status logging{open_log(description, registry)};
        if (!logging.is_ok())
        {
            report.push_back({logging.code(), {}, "cannot create the log files"});
            return logging;
        }
    }
    return configured;
}

Status System::open_log(const System_description& description, const Component_registry& registry)
{
    if (services_.output == nullptr)
    {
        return Status{};
    }
    Log_settings settings{};
    settings.queue_capacity = static_cast<std::size_t>(description.logging.queue_capacity);
    settings.minimum_severity = description.logging.minimum_severity;
    for (const Recording_description& recording : description.logging.recordings)
    {
        settings.recordings.push_back(
            {parts_->properties.find(recording.property).value(), description.base_rate_hz / recording.rate_hz});
    }
    for (const Component_description& component : description.components)
    {
        settings.component_names.push_back(component.id);
    }
    parts_->log = std::make_unique<Run_log>(parts_->properties, std::move(settings));

    std::vector<std::size_t> sequence{};
    for (const Plan_entry& entry : parts_->engine->plan().entries)
    {
        sequence.push_back(entry.component);
    }
    const Status opened{parts_->log->open(*services_.output)};
    const Status described{
        write_file(*services_.output, "configuration.txt", describe(description, registry.catalog(), sequence))};
    return opened.is_ok() ? described : opened;
}

Status System::initialize()
{
    if (state_ != System_state::configured)
    {
        return reject(System_state::initialized);
    }
    for (const Plan_entry& entry : parts_->engine->plan().entries)
    {
        const Status status{parts_->components.initialize(entry.component, now())};
        if (!status.is_ok())
        {
            return fail(status);
        }
    }
    return enter(System_state::initialized);
}

Status System::start() noexcept
{
    if (!is_valid_transition(state_, System_state::running))
    {
        return reject(System_state::running);
    }
    if (state_ == System_state::initialized)
    {
        for (const Plan_entry& entry : parts_->engine->plan().entries)
        {
            const Status status{parts_->components.enable(entry.component, now())};
            if (!status.is_ok() && (parts_->components.fault_policy(entry.component) == Fault_policy::shut_down_system))
            {
                return fail(status);
            }
        }
    }
    // After a pause, continue from the current tick instead of trying to catch up.
    epoch_ = Time_point::from_ns(services_.time.now().ns() - now().ns());
    just_started_ = true;
    return enter(System_state::running);
}

Status System::step() noexcept
{
    if (state_ != System_state::running)
    {
        return Status{Status_code::invalid_state};
    }
    Status status{wait_for_tick()};
    if (!status.is_ok())
    {
        return fail(status);
    }
    parts_->properties.begin_tick(now());
    write_framework_properties();
    status = parts_->engine->execute_tick(tick_, now());
    log_tick(); // also after a fault, to show the state that it left
    if (status.is_ok() && (parts_->max_overruns > 0) && (parts_->engine->overruns() >= parts_->max_overruns))
    {
        record_event(Event_code::shutdown_requested, Severity::fatal, parts_->engine->overruns());
        status = Status{Status_code::capacity_exceeded};
    }
    if (!status.is_ok())
    {
        return fail(status);
    }
    drain_events();
    ++tick_;
    return Status{};
}

Status System::run(const std::int64_t ticks) noexcept
{
    Status status{(state_ == System_state::running) ? Status{} : Status{Status_code::invalid_state}};
    for (std::int64_t i{0}; (i < ticks) && status.is_ok(); ++i)
    {
        status = step();
    }
    return status;
}

Status System::pause() noexcept
{
    return enter(System_state::paused);
}

Status System::reset() noexcept
{
    if (state_ != System_state::paused)
    {
        return reject(System_state::initialized);
    }
    Component_manager& components{parts_->components};
    parts_->properties.reset_values();
    tick_ = 0;
    slip_ = Duration{};
    parts_->engine->reset_statistics();
    for (const Plan_entry& entry : parts_->engine->plan().entries)
    {
        if (components.state(entry.component) == Component_state::enabled)
        {
            // A failure is recorded and leaves the component faulted, which reset() below can clear.
            static_cast<void>(components.disable(entry.component, now()));
        }
        const Status status{components.reset(entry.component, now())};
        if (!status.is_ok())
        {
            return fail(status);
        }
    }
    // Disabling marked the outputs invalid. Clear that too, so that a second run starts like the first.
    parts_->properties.reset_values();
    return enter(System_state::initialized);
}

void System::shut_down() noexcept
{
    if (state_ != System_state::shut_down)
    {
        shut_down_components();
        static_cast<void>(enter(System_state::shut_down)); // valid from every other state
        drain_events();
        write_summary();
    }
}

Status System::enable_component(const std::string_view name) noexcept
{
    if ((state_ != System_state::running) && (state_ != System_state::paused))
    {
        return Status{Status_code::invalid_state};
    }
    const Result<std::size_t> index{parts_->components.find(name)};
    return index.is_ok() ? parts_->components.enable(index.value(), now()) : index.status();
}

Status System::disable_component(const std::string_view name) noexcept
{
    if ((state_ != System_state::running) && (state_ != System_state::paused))
    {
        return Status{Status_code::invalid_state};
    }
    const Result<std::size_t> index{parts_->components.find(name)};
    return index.is_ok() ? parts_->components.disable(index.value(), now()) : index.status();
}

// ---- State ----

Status System::enter(const System_state next) noexcept
{
    if (!is_valid_transition(state_, next))
    {
        return reject(next);
    }
    state_ = next;
    record_event(Event_code::state_changed, (next == System_state::faulted) ? Severity::fatal : Severity::info,
                 static_cast<std::int64_t>(next));
    if ((parts_ != nullptr) && parts_->status.is_connected())
    {
        static_cast<void>(parts_->status.write(static_cast<std::uint32_t>(next), now())); // has no bounds
    }
    return Status{};
}

Status System::reject(const System_state requested) noexcept
{
    record_event(Event_code::transition_rejected, Severity::warning, static_cast<std::int64_t>(requested));
    return Status{Status_code::invalid_state};
}

void System::record_event(const Event_code code, const Severity severity, const std::int64_t detail) noexcept
{
    // Before configure() there is no queue; the caller still gets the returned status.
    if (parts_ != nullptr)
    {
        Event event{};
        event.time = now();
        event.code = code;
        event.severity = severity;
        event.detail = detail;
        parts_->events.record(event);
    }
}

// Common path for every unrecoverable failure. Returns the original status.
Status System::fail(const Status status) noexcept
{
    shut_down_components();
    static_cast<void>(enter(System_state::faulted)); // valid from every state that can fail
    drain_events();
    return status;
}

void System::shut_down_components() noexcept
{
    if (parts_ == nullptr)
    {
        return;
    }
    if (parts_->engine != nullptr)
    {
        const std::vector<Plan_entry>& entries{parts_->engine->plan().entries};
        for (std::size_t remaining{entries.size()}; remaining > 0U; --remaining)
        {
            parts_->components.shut_down(entries[remaining - 1U].component, now());
        }
    }
    else
    {
        // configure() failed before there was an execution order.
        for (std::size_t remaining{parts_->components.size()}; remaining > 0U; --remaining)
        {
            parts_->components.shut_down(remaining - 1U, now());
        }
    }
}

// ---- Main loop ----

Time_point System::now() const noexcept
{
    const bool has_plan{(parts_ != nullptr) && (parts_->engine != nullptr)};
    return has_plan ? tick_time(tick_, parts_->engine->plan().base_rate_hz) : Time_point{};
}

Status System::wait_for_tick() noexcept
{
    const Time_point due{Time_point::from_ns(epoch_.ns() + now().ns())};
    const Duration late{services_.time.now() - due};
    // The first tick after start() begins slightly late by nature. That is not a slip.
    const bool can_be_late{parts_->is_wall_clock && !just_started_};
    just_started_ = false;
    if (can_be_late && (late.ns() > 0))
    {
        epoch_ = Time_point::from_ns(epoch_.ns() + late.ns());
        slip_ = Duration::from_ns(slip_.ns() + late.ns());
        record_event(Event_code::tick_slip, Severity::warning, late.ns());
        return Status{};
    }
    return services_.time.wait_until(due);
}

void System::write_framework_properties() noexcept
{
    constexpr float64 ns_per_s{1.0e9};
    const Event_queue& events{parts_->events};
    // These have no bounds and are always finite, so the writes cannot be rejected.
    static_cast<void>(parts_->time.write(static_cast<float64>(now().ns()) / ns_per_s, now()));
    static_cast<void>(parts_->tick.write(tick_, now()));
    static_cast<void>(parts_->error_count.write(events.count(Severity::error) + events.count(Severity::fatal), now()));
}

void System::drain_events() noexcept
{
    if ((parts_ == nullptr) || (sinks_.empty() && (parts_->log == nullptr)))
    {
        return;
    }
    for (std::optional<Event> event{parts_->events.pop()}; event.has_value(); event = parts_->events.pop())
    {
        if (parts_->log != nullptr)
        {
            // A failure is kept by the log and reported once, by log_tick() and log_status().
            static_cast<void>(parts_->log->consume(*event));
        }
        for (HAL::Diagnostic_sink* const sink : sinks_)
        {
            if (!sink->consume(*event).is_ok())
            {
                ++failed_sink_writes_;
            }
        }
    }
}

void System::log_tick() noexcept
{
    if (parts_->log != nullptr)
    {
        const std::int64_t dropped_before{parts_->log->dropped()};
        parts_->log->sample(tick_, now());
        parts_->log->write_samples();
        const std::int64_t dropped{parts_->log->dropped() - dropped_before};
        if (dropped > 0)
        {
            record_event(Event_code::log_records_dropped, Severity::warning, dropped);
        }
        const Status status{parts_->log->status()};
        if (!status.is_ok() && !parts_->has_reported_log_failure)
        {
            parts_->has_reported_log_failure = true;
            record_event(Event_code::log_write_failed, Severity::error, static_cast<std::int64_t>(status.code()));
        }
    }
}

// Runs once, during shutdown, when allocation is allowed again.
void System::write_summary() noexcept
{
    if ((parts_ != nullptr) && (parts_->log != nullptr) && (parts_->engine != nullptr))
    {
        static_cast<void>(parts_->log->flush()); // a failure is kept in its status
        const Run_summary summary{tick_, now(), slip_, parts_->log->dropped()};
        const Status report{write_file(*services_.output, "report.txt",
                                       describe_run(summary, parts_->components, parts_->events, *parts_->engine))};
        const Status timing{
            write_file(*services_.output, "timing.csv", describe_timing(summary, parts_->components, *parts_->engine))};
        parts_->summary_status = report.is_ok() ? timing : report;
    }
}

// ---- Queries ----

System_state System::state() const noexcept
{
    return state_;
}

std::int64_t System::tick() const noexcept
{
    return tick_;
}

Duration System::slip() const noexcept
{
    return slip_;
}

std::int64_t System::failed_sink_writes() const noexcept
{
    return failed_sink_writes_;
}

Status System::log_status() const noexcept
{
    Status status{};
    if ((parts_ != nullptr) && (parts_->log != nullptr))
    {
        status = parts_->log->status().is_ok() ? parts_->summary_status : parts_->log->status();
    }
    return status;
}

std::int64_t System::configured_ticks() const noexcept
{
    return (parts_ != nullptr) ? parts_->configured_ticks : 0;
}

Property_store* System::properties() noexcept
{
    return (parts_ != nullptr) ? &parts_->properties : nullptr;
}

Event_queue* System::events() noexcept
{
    return (parts_ != nullptr) ? &parts_->events : nullptr;
}

const Component_manager* System::components() const noexcept
{
    return (parts_ != nullptr) ? &parts_->components : nullptr;
}

const Execution_engine* System::engine() const noexcept
{
    return (parts_ != nullptr) ? parts_->engine.get() : nullptr;
}

} // namespace GAF
