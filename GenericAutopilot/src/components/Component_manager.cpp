// Component lifecycle management.
#include <GAF/components/Component_manager.h>
#include <GAF/configuration/Configuration_validator.h>
#include <GAF/core/Assertion.h>

#include <utility>

namespace GAF
{
namespace
{

Port_connections to_connections(const std::vector<Connection>& connections)
{
    Port_connections result{};
    for (const Connection& connection : connections)
    {
        result.emplace(connection.port, Port_connection{connection.property, connection.max_age, connection.delayed});
    }
    return result;
}

} // namespace

Component_manager::Component_manager(Property_store& store, Event_recorder& events) : store_{store}, events_{events}
{
}

Component_manager::~Component_manager()
{
    for (std::size_t remaining{records_.size()}; remaining > 0U; --remaining)
    {
        shut_down(remaining - 1U, Time_point{});
    }
}

Status Component_manager::configure(const System_description& system,
                                    const Component_registry& registry,
                                    Configuration_report& report)
{
    GAF_ASSERT(records_.empty());
    records_.reserve(system.components.size());
    bool all_configured{true};
    for (std::size_t i{0U}; i < system.components.size(); ++i)
    {
        const Component_description& description{system.components[i]};
        Record record{};
        record.name = description.id;
        record.on_fault = description.on_fault;
        records_.push_back(std::move(record));
        const bool configured{configure_one(description, registry, i, report)};
        all_configured = all_configured && configured;
    }
    return all_configured ? Status{} : Status{Status_code::invalid_configuration};
}

bool Component_manager::configure_one(const Component_description& description,
                                      const Component_registry& registry,
                                      const std::size_t index,
                                      Configuration_report& report)
{
    Record& record{records_[index]};
    const auto fail = [&report, &description](const Status_code code, const std::string& message)
    {
        report.push_back({code, description.where, "component '" + description.id + "': " + message});
        return false;
    };
    const Component_descriptor* const descriptor{registry.catalog().find(description.type)};
    record.component = registry.create(description.type);
    if ((descriptor == nullptr) || (record.component == nullptr))
    {
        return fail(Status_code::not_found, "type '" + description.type + "' could not be created");
    }
    const Result<Output_port<std::uint32_t>> status{
        store_.claim_output<std::uint32_t>(component_status_path(description.id), Unit{}, framework_id)};
    const Result<Parameter_set> parameters{resolve_parameters(description, *descriptor, report)};
    if (!status.is_ok() || !parameters.is_ok())
    {
        return fail(Status_code::invalid_configuration, "status property or parameters are not available");
    }
    record.status = status.value();
    for (const Connection& input : description.inputs)
    {
        const Result<Property_id> property{store_.find(input.property)};
        if (!property.is_ok())
        {
            return fail(Status_code::not_found, "property '" + input.property + "' is not defined");
        }
        record.inputs.push_back({property.value(), input.max_age, input.delayed, Quality::never_written});
    }

    Port_binder ports{store_, *descriptor, component_id_for(index), to_connections(description.inputs),
                      to_connections(description.outputs)};
    const Status outcome{finish(index, Component_operation::configure,
                                record.component->configure(parameters.value(), ports), Time_point{})};
    if (!outcome.is_ok())
    {
        return fail(outcome.code(), "configure() failed");
    }
    const std::string_view unbound{ports.first_unbound()};
    if (!unbound.empty())
    {
        return fail(Status_code::component_fault, "configure() did not bind port '" + std::string{unbound} + "'");
    }
    return true;
}

Status
Component_manager::begin(const std::size_t index, const Component_operation operation, const Time_point now) noexcept
{
    if (index >= records_.size())
    {
        return Status{Status_code::not_found};
    }
    if (!is_allowed(records_[index].state, operation))
    {
        record_event(Event_code::transition_rejected, Severity::warning, index, static_cast<std::int64_t>(operation),
                     now);
        return Status{Status_code::invalid_state};
    }
    return Status{};
}

Status Component_manager::finish(const std::size_t index,
                                 const Component_operation operation,
                                 const Status outcome,
                                 const Time_point now) noexcept
{
    Record& record{records_[index]};
    if (outcome.is_ok())
    {
        set_state(record, next_state(record.state, operation), now);
        return Status{};
    }
    set_state(record, Component_state::faulted, now);
    store_.invalidate_outputs(component_id_for(index));
    record_event(Event_code::component_fault, Severity::error, index, static_cast<std::int64_t>(outcome.code()), now);
    return Status{Status_code::component_fault};
}

Status Component_manager::initialize(const std::size_t index, const Time_point now)
{
    const Status allowed{begin(index, Component_operation::initialize, now)};
    return allowed.is_ok()
               ? finish(index, Component_operation::initialize, records_[index].component->initialize(), now)
               : allowed;
}

Status Component_manager::enable(const std::size_t index, const Time_point now) noexcept
{
    const Status allowed{begin(index, Component_operation::enable, now)};
    return allowed.is_ok() ? finish(index, Component_operation::enable, records_[index].component->enable(), now)
                           : allowed;
}

Status Component_manager::disable(const std::size_t index, const Time_point now) noexcept
{
    const Status allowed{begin(index, Component_operation::disable, now)};
    if (!allowed.is_ok())
    {
        return allowed;
    }
    // Nothing will refresh the outputs, and a reader without a max-age would not notice.
    store_.invalidate_outputs(component_id_for(index));
    return finish(index, Component_operation::disable, records_[index].component->disable(), now);
}

Status Component_manager::reset(const std::size_t index, const Time_point now) noexcept
{
    const Status allowed{begin(index, Component_operation::reset, now)};
    if (!allowed.is_ok())
    {
        return allowed;
    }
    Record& record{records_[index]};
    record.report = Component_report{};
    for (Input_watch& input : record.inputs)
    {
        input.last = Quality::never_written;
    }
    return finish(index, Component_operation::reset, record.component->reset(), now);
}

Status Component_manager::execute(const std::size_t index, const Execution_context& context) noexcept
{
    const Status allowed{begin(index, Component_operation::execute, context.now)};
    if (!allowed.is_ok())
    {
        return allowed;
    }
    watch_inputs(index, context.now);
    Record& record{records_[index]};
    Status outcome{record.component->execute(context)};
    const Component_report report{record.component->report()};
    if (report.health != record.report.health)
    {
        const Severity severity{(report.health == Health::healthy)    ? Severity::info
                                : (report.health == Health::degraded) ? Severity::warning
                                                                      : Severity::error};
        record_event(Event_code::health_changed, severity, index, report.detail_code, context.now);
    }
    record.report = report;
    if (outcome.is_ok() && (report.health == Health::failed))
    {
        outcome = Status{Status_code::component_fault};
    }
    return finish(index, Component_operation::execute, outcome, context.now);
}

void Component_manager::shut_down(const std::size_t index, const Time_point now) noexcept
{
    if ((index < records_.size()) && (records_[index].state != Component_state::shut_down))
    {
        Record& record{records_[index]};
        if (record.state == Component_state::enabled)
        {
            static_cast<void>(disable(index, now)); // a failure is recorded, and shutdown continues
        }
        // A component in the created state was never configured, so it has nothing to release.
        if ((record.component != nullptr) && (record.state != Component_state::created))
        {
            record.component->shutdown();
        }
        store_.invalidate_outputs(component_id_for(index));
        set_state(record, Component_state::shut_down, now);
    }
}

void Component_manager::set_state(Record& record, const Component_state state, const Time_point now) noexcept
{
    record.state = state;
    if (record.status.is_connected())
    {
        // Cannot fail: the property has no bounds.
        static_cast<void>(record.status.write(static_cast<std::uint32_t>(state), now));
    }
}

void Component_manager::watch_inputs(const std::size_t index, const Time_point now) noexcept
{
    for (Input_watch& input : records_[index].inputs)
    {
        const Quality quality{store_.input_quality(input.property, input.max_age, input.delayed, now)};
        if (quality != input.last)
        {
            const bool was_bad{(input.last == Quality::stale) || (input.last == Quality::invalid)};
            const bool is_bad{(quality == Quality::stale) || (quality == Quality::invalid)};
            if (was_bad || is_bad) // the first valid value is expected, not an event
            {
                Event event{};
                event.time = now;
                event.code = (quality == Quality::stale)     ? Event_code::input_became_stale
                             : (quality == Quality::invalid) ? Event_code::input_became_invalid
                                                             : Event_code::input_recovered;
                event.severity = is_bad ? Severity::warning : Severity::info;
                event.source = component_id_for(index);
                event.property = input.property;
                events_.record(event);
            }
            input.last = quality;
        }
    }
}

void Component_manager::record_event(const Event_code code,
                                     const Severity severity,
                                     const std::size_t index,
                                     const std::int64_t detail,
                                     const Time_point now) noexcept
{
    Event event{};
    event.time = now;
    event.code = code;
    event.severity = severity;
    event.source = component_id_for(index);
    event.detail = detail;
    events_.record(event);
}

std::size_t Component_manager::size() const noexcept
{
    return records_.size();
}

Component_state Component_manager::state(const std::size_t index) const noexcept
{
    GAF_ASSERT(index < records_.size());
    return records_[index].state;
}

Component_report Component_manager::report(const std::size_t index) const noexcept
{
    GAF_ASSERT(index < records_.size());
    return records_[index].report;
}

Fault_policy Component_manager::fault_policy(const std::size_t index) const noexcept
{
    GAF_ASSERT(index < records_.size());
    return records_[index].on_fault;
}

const std::string& Component_manager::name(const std::size_t index) const noexcept
{
    GAF_ASSERT(index < records_.size());
    return records_[index].name;
}

Result<std::size_t> Component_manager::find(const std::string_view name) const noexcept
{
    for (std::size_t i{0U}; i < records_.size(); ++i)
    {
        if (records_[i].name == name)
        {
            return Result<std::size_t>{i};
        }
    }
    return Result<std::size_t>{Status_code::not_found};
}

} // namespace GAF
