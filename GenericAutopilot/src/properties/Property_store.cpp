// Property storage and ports.
#include <GAF/core/Assertion.h>
#include <GAF/diagnostics/Event_recorder.h>
#include <GAF/properties/Property_store.h>

#include <cmath>

namespace GAF
{
namespace
{

float64 as_event_value(const Property_value& value) noexcept
{
    const float64* const number{std::get_if<float64>(&value)};
    return (number != nullptr) ? *number : 0.0;
}

// Constants, external settings, and their readers have a usable value from the start. Outputs do not
// exist until they are written.
Quality initial_quality(const Access access) noexcept
{
    const bool has_value{(access == Access::constant) || (access == Access::external_write)};
    return has_value ? Quality::valid : Quality::never_written;
}

// Calls the action with the slot vector of every property type.
template <typename Slot_vectors, typename Action>
void for_each_type(Slot_vectors& slots, const Action& action) noexcept
{
    static_assert(std::tuple_size_v<Slot_vectors> == 8U, "add a call below for each new property type");
    action(std::get<std::vector<Property_slot<bool>>>(slots));
    action(std::get<std::vector<Property_slot<std::int32_t>>>(slots));
    action(std::get<std::vector<Property_slot<std::uint32_t>>>(slots));
    action(std::get<std::vector<Property_slot<std::int64_t>>>(slots));
    action(std::get<std::vector<Property_slot<float64>>>(slots));
    action(std::get<std::vector<Property_slot<Text>>>(slots));
    action(std::get<std::vector<Property_slot<Vector3_value>>>(slots));
    action(std::get<std::vector<Property_slot<Attitude_value>>>(slots));
}

} // namespace

std::string_view to_text(const Quality quality) noexcept
{
    std::string_view text{"unknown"};
    switch (quality)
    {
    case Quality::never_written:
        text = "never-written";
        break;
    case Quality::valid:
        text = "valid";
        break;
    case Quality::stale:
        text = "stale";
        break;
    case Quality::invalid:
        text = "invalid";
        break;
    }
    return text;
}

Quality quality_for_reader(const Quality quality,
                           const Time_point time,
                           const Access access,
                           const Duration max_age,
                           const Time_point now) noexcept
{
    Quality result{quality};
    if ((access != Access::constant) && (quality == Quality::valid))
    {
        const Duration age{now - time};
        if (age.ns() < 0)
        {
            result = Quality::invalid;
        }
        else if ((max_age.ns() > 0) && (age.ns() > max_age.ns()))
        {
            result = Quality::stale;
        }
        else
        {
            // Recent enough for this reader.
        }
    }
    return result;
}

template <typename T>
Sample<T> Input_port<T>::read(const Time_point now) const noexcept
{
    Sample<T> sample{};
    sample.quality = Quality::invalid;
    if (slot_ != nullptr)
    {
        sample = delayed_ ? slot_->latched : slot_->current;
        sample.quality = quality_for_reader(sample.quality, sample.time, slot_->access, max_age_, now);
    }
    return sample;
}

template <typename T>
Status Output_port<T>::write(const T& value, const Time_point time) noexcept
{
    if (slot_ == nullptr)
    {
        return Status{Status_code::invalid_state};
    }
    const Property_value wrapped{value};
    const Status status{check_value(wrapped, slot_->minimum, slot_->maximum)};
    if (status.is_ok())
    {
        slot_->current = Sample<T>{value, time, Quality::valid};
    }
    else
    {
        slot_->current.quality = Quality::invalid;
        Event event{};
        event.time = time;
        event.code = Event_code::write_rejected;
        event.severity = Severity::error;
        event.source = slot_->owner;
        event.property = slot_->id;
        event.detail = static_cast<std::int64_t>(status.code());
        event.value = as_event_value(wrapped);
        slot_->events->record(event);
    }
    return status;
}

template <typename T>
void Output_port<T>::invalidate() noexcept
{
    if (slot_ != nullptr)
    {
        slot_->current.quality = Quality::invalid;
    }
}

Property_store::Property_store(Event_recorder& events, const std::size_t external_write_capacity)
    : events_{events}, external_writes_(external_write_capacity)
{
}

template <typename T>
void Property_store::add_slot(const Property_definition& definition, const Property_id id)
{
    Property_slot<T> slot{};
    slot.current.value = std::get<T>(definition.default_value);
    slot.current.quality = initial_quality(definition.access);
    slot.latched = slot.current;
    slot.minimum = definition.minimum;
    slot.maximum = definition.maximum;
    slot.id = id;
    slot.access = definition.access;
    slot.events = &events_;
    Slots<T>& slots{std::get<Slots<T>>(slots_)};
    entries_.push_back(Entry{definition, slots.size()});
    slots.push_back(slot);
}

Status Property_store::define(const Property_definition& definition)
{
    if (sealed_)
    {
        return Status{Status_code::invalid_state};
    }
    const Status status{check_definition(definition)};
    if (!status.is_ok())
    {
        return status;
    }
    const Property_id id{static_cast<std::uint32_t>(entries_.size())};
    if (!ids_.emplace(definition.path, id).second)
    {
        return Status{Status_code::already_exists};
    }
    std::visit([this, &definition, id](const auto& value) { add_slot<std::decay_t<decltype(value)>>(definition, id); },
               definition.default_value);
    return Status{};
}

Status Property_store::seal() noexcept
{
    if (sealed_)
    {
        return Status{Status_code::invalid_state};
    }
    sealed_ = true;
    return Status{};
}

template <typename T>
Result<Property_slot<T>*> Property_store::find_slot(const std::string_view path, const Unit& unit)
{
    using Found = Result<Property_slot<T>*>;
    if (!sealed_)
    {
        return Found{Status_code::invalid_state};
    }
    const auto found = ids_.find(path);
    if (found == ids_.end())
    {
        return Found{Status_code::not_found};
    }
    const Entry& target{entries_[found->second.value]};
    if (target.definition.type != type_for<T>())
    {
        return Found{Status_code::type_mismatch};
    }
    if (!is_si(unit) || !is_same_dimension(unit, target.definition.unit))
    {
        return Found{Status_code::unit_mismatch};
    }
    return Found{&std::get<Slots<T>>(slots_)[target.slot]};
}

template <typename T>
Result<Input_port<T>> Property_store::resolve_input(const std::string_view path, const Input_options& options)
{
    if (options.max_age.ns() < 0)
    {
        return Result<Input_port<T>>{Status_code::invalid_argument};
    }
    const Result<Property_slot<T>*> slot{find_slot<T>(path, options.unit)};
    if (!slot.is_ok())
    {
        return Result<Input_port<T>>{slot.status().code()};
    }
    slot.value()->is_latched = slot.value()->is_latched || options.delayed;
    Input_port<T> port{};
    port.slot_ = slot.value();
    port.max_age_ = options.max_age;
    port.delayed_ = options.delayed;
    return Result<Input_port<T>>{port};
}

template <typename T>
Result<Output_port<T>>
Property_store::claim_output(const std::string_view path, const Unit& unit, const Component_id owner)
{
    const Result<Property_slot<T>*> slot{find_slot<T>(path, unit)};
    if (!slot.is_ok())
    {
        return Result<Output_port<T>>{slot.status().code()};
    }
    const Access required{(owner == framework_id) ? Access::framework_write : Access::owner_write};
    if (slot.value()->access != required)
    {
        return Result<Output_port<T>>{Status_code::permission_denied};
    }
    if (slot.value()->is_claimed)
    {
        return Result<Output_port<T>>{Status_code::already_exists};
    }
    slot.value()->is_claimed = true;
    slot.value()->owner = owner;
    Output_port<T> port{};
    port.slot_ = slot.value();
    return Result<Output_port<T>>{port};
}

void Property_store::begin_tick(const Time_point now) noexcept
{
    for (std::size_t i{0U}; i < external_write_count_; ++i)
    {
        const External_write& request{external_writes_[i]};
        const std::size_t slot_index{entries_[request.id.value].slot};
        std::visit(
            [this, slot_index, now](const auto& value)
            {
                using T = std::decay_t<decltype(value)>;
                std::get<Slots<T>>(slots_)[slot_index].current = Sample<T>{value, now, Quality::valid};
            },
            request.value);
    }
    external_write_count_ = 0U;

    const auto latch = [](auto& slots)
    {
        for (auto& slot : slots)
        {
            if (slot.is_latched)
            {
                slot.latched = slot.current;
            }
        }
    };
    for_each_type(slots_, latch);
}

void Property_store::invalidate_outputs(const Component_id owner) noexcept
{
    const auto invalidate = [owner](auto& slots)
    {
        for (auto& slot : slots)
        {
            if (slot.is_claimed && (slot.owner == owner))
            {
                slot.current.quality = Quality::invalid;
            }
        }
    };
    for_each_type(slots_, invalidate);
}

void Property_store::reset_values() noexcept
{
    external_write_count_ = 0U;
    for (const Entry& target : entries_)
    {
        std::visit(
            [this, &target](const auto& value)
            {
                using T = std::decay_t<decltype(value)>;
                Property_slot<T>& slot{std::get<Slots<T>>(slots_)[target.slot]};
                slot.current = Sample<T>{value, Time_point{}, initial_quality(target.definition.access)};
                slot.latched = slot.current;
            },
            target.definition.default_value);
    }
}

Status
Property_store::request_external_write(const Property_id id, const Property_value& value, const Time_point now) noexcept
{
    Status status{};
    const Entry* const target{entry(id)};
    if (!sealed_)
    {
        status = Status{Status_code::invalid_state};
    }
    else if (target == nullptr)
    {
        status = Status{Status_code::not_found};
    }
    else if (target->definition.access != Access::external_write)
    {
        status = Status{Status_code::permission_denied};
    }
    else if (type_of(value) != target->definition.type)
    {
        status = Status{Status_code::type_mismatch};
    }
    else
    {
        status = check_value(value, target->definition.minimum, target->definition.maximum);
    }
    if (status.is_ok() && (external_write_count_ == external_writes_.size()))
    {
        status = Status{Status_code::capacity_exceeded};
    }

    if (status.is_ok())
    {
        external_writes_[external_write_count_] = External_write{id, value};
        ++external_write_count_;
    }
    else
    {
        Event event{};
        event.time = now;
        event.code = Event_code::external_write_rejected;
        event.severity = Severity::warning;
        event.property = id;
        event.detail = static_cast<std::int64_t>(status.code());
        event.value = as_event_value(value);
        events_.record(event);
    }
    return status;
}

Result<Property_id> Property_store::find(const std::string_view path) const noexcept
{
    const auto found = ids_.find(path);
    return (found != ids_.end()) ? Result<Property_id>{found->second} : Result<Property_id>{Status_code::not_found};
}

std::size_t Property_store::size() const noexcept
{
    return entries_.size();
}

const Property_store::Entry* Property_store::entry(const Property_id id) const noexcept
{
    return (id.value < entries_.size()) ? &entries_[id.value] : nullptr;
}

const Property_definition* Property_store::definition(const Property_id id) const noexcept
{
    const Entry* const target{entry(id)};
    return (target != nullptr) ? &target->definition : nullptr;
}

Component_id Property_store::owner(const Property_id id) const noexcept
{
    Component_id result{framework_id};
    const Entry* const target{entry(id)};
    if (target != nullptr)
    {
        std::visit([this, target, &result](const auto& value)
                   { result = std::get<Slots<std::decay_t<decltype(value)>>>(slots_)[target->slot].owner; },
                   target->definition.default_value);
    }
    return result;
}

Quality Property_store::input_quality(const Property_id id,
                                      const Duration max_age,
                                      const bool delayed,
                                      const Time_point now) const noexcept
{
    Quality result{Quality::invalid};
    const Entry* const target{entry(id)};
    if (target != nullptr)
    {
        std::visit(
            [this, target, max_age, delayed, now, &result](const auto& value)
            {
                const auto& slot = std::get<Slots<std::decay_t<decltype(value)>>>(slots_)[target->slot];
                const auto& read = delayed ? slot.latched : slot.current;
                result = quality_for_reader(read.quality, read.time, slot.access, max_age, now);
            },
            target->definition.default_value);
    }
    return result;
}

Result<Sample<Property_value>> Property_store::sample(const Property_id id) const noexcept
{
    const Entry* const target{entry(id)};
    if (target == nullptr)
    {
        return Result<Sample<Property_value>>{Status_code::not_found};
    }
    Sample<Property_value> result{};
    std::visit(
        [this, target, &result](const auto& value)
        {
            const auto& current = std::get<Slots<std::decay_t<decltype(value)>>>(slots_)[target->slot].current;
            result = Sample<Property_value>{Property_value{current.value}, current.time, current.quality};
        },
        target->definition.default_value);
    return Result<Sample<Property_value>>{result};
}

// The complete list of supported types.
template class Input_port<bool>;
template class Input_port<std::int32_t>;
template class Input_port<std::uint32_t>;
template class Input_port<std::int64_t>;
template class Input_port<float64>;
template class Input_port<Text>;
template class Input_port<Vector3_value>;
template class Input_port<Attitude_value>;
template class Output_port<bool>;
template class Output_port<std::int32_t>;
template class Output_port<std::uint32_t>;
template class Output_port<std::int64_t>;
template class Output_port<float64>;
template class Output_port<Text>;
template class Output_port<Vector3_value>;
template class Output_port<Attitude_value>;
template Result<Input_port<bool>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<std::int32_t>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<std::uint32_t>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<std::int64_t>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<float64>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<Text>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<Vector3_value>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Input_port<Attitude_value>> Property_store::resolve_input(std::string_view, const Input_options&);
template Result<Output_port<bool>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<std::int32_t>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<std::uint32_t>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<std::int64_t>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<float64>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<Text>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<Vector3_value>> Property_store::claim_output(std::string_view, const Unit&, Component_id);
template Result<Output_port<Attitude_value>> Property_store::claim_output(std::string_view, const Unit&, Component_id);

} // namespace GAF
