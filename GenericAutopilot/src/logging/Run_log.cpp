// CSV output.
#include <GAF/logging/Run_log.h>
#include <GAF/properties/Recording_format.h>

#include <utility>

namespace GAF
{
namespace
{

constexpr std::string_view event_header{"time-ns,severity,event,source,property,detail,value\n"};

bool has_property(const Event_code code) noexcept
{
    return (code == Event_code::input_became_stale) || (code == Event_code::input_became_invalid) ||
           (code == Event_code::input_recovered) || (code == Event_code::write_rejected) ||
           (code == Event_code::external_write_rejected);
}

bool has_value(const Event_code code) noexcept
{
    return (code == Event_code::write_rejected) || (code == Event_code::external_write_rejected);
}

} // namespace

bool is_timing_event(const Event_code code) noexcept
{
    return (code == Event_code::deadline_overrun) || (code == Event_code::tick_slip);
}

Run_log::Run_log(const Property_store& store, Log_settings settings)
    : store_{store}, settings_{std::move(settings)}, queue_(settings_.queue_capacity)
{
    for (const Recording& recording : settings_.recordings)
    {
        const Property_definition* const property{store_.definition(recording.property)};
        std::string label{};
        if (property != nullptr)
        {
            label.append(",").append(property->path).append(",").append(to_text(property->type));
            label.append(",").append(property->unit.symbol).append(",");
        }
        labels_.push_back(std::move(label));
    }
}

Status Run_log::open(HAL::Output_directory& directory)
{
    struct Target
    {
        const char* name;
        std::string header;
        File& file;
    };
    const Target targets[]{{"properties.csv", std::string{recording_header} + "\n", properties_},
                           {"events.csv", std::string{event_header}, events_},
                           {"timing-events.csv", std::string{event_header}, timing_events_}};
    for (const Target& target : targets)
    {
        Result<File> created{directory.create(target.name)};
        if (created.is_ok())
        {
            target.file = std::move(created.value());
            write(*target.file, target.header);
        }
        else if (status_.is_ok())
        {
            status_ = created.status();
        }
        else
        {
            // Only the first failure is kept.
        }
    }
    return status_;
}

void Run_log::sample(const std::int64_t tick, const Time_point now) noexcept
{
    for (std::size_t i{0U}; i < settings_.recordings.size(); ++i)
    {
        const Recording& recording{settings_.recordings[i]};
        if ((tick % recording.divider) == 0)
        {
            const Result<Sample<Property_value>> current{store_.sample(recording.property)};
            if (current.is_ok() && (queued_ < queue_.size()))
            {
                queue_[queued_] = Sampled{i, now, current.value().value, current.value().quality};
                ++queued_;
            }
            else
            {
                ++dropped_;
            }
        }
    }
}

void Run_log::write_samples() noexcept
{
    if (properties_ != nullptr)
    {
        for (std::size_t i{0U}; i < queued_; ++i)
        {
            const Sampled& sampled{queue_[i]};
            write_value(*properties_, Property_value{sampled.time.ns()});
            write(*properties_, labels_[sampled.recording]);
            write_value(*properties_, sampled.value);
            write(*properties_, ",");
            write(*properties_, to_text(sampled.quality));
            write(*properties_, "\n");
        }
    }
    queued_ = 0U;
}

Status Run_log::consume(const Event& event) noexcept
{
    const File& file{is_timing_event(event.code) ? timing_events_ : events_};
    if ((file != nullptr) && (event.severity >= settings_.minimum_severity))
    {
        const Property_definition* const property{has_property(event.code) ? store_.definition(event.property)
                                                                           : nullptr};
        write_value(*file, Property_value{event.time.ns()});
        for (const std::string_view field :
             {to_text(event.severity), to_text(event.code), component_name(event.source),
              (property != nullptr) ? std::string_view{property->path} : std::string_view{}})
        {
            write(*file, ",");
            write(*file, field);
        }
        write(*file, ",");
        write_value(*file, Property_value{event.detail});
        write(*file, ",");
        if (has_value(event.code))
        {
            write_value(*file, Property_value{event.value});
        }
        write(*file, "\n");
    }
    return status_;
}

Status Run_log::flush() noexcept
{
    for (const File* const file : {&properties_, &events_, &timing_events_})
    {
        if (*file != nullptr)
        {
            const Status flushed{(*file)->flush()};
            status_ = status_.is_ok() ? flushed : status_;
        }
    }
    return status_;
}

std::int64_t Run_log::dropped() const noexcept
{
    return dropped_;
}

Status Run_log::status() const noexcept
{
    return status_;
}

void Run_log::write(HAL::Output_file& file, const std::string_view text) noexcept
{
    if (status_.is_ok())
    {
        status_ = file.write(text);
    }
}

void Run_log::write_value(HAL::Output_file& file, const Property_value& value) noexcept
{
    Value_buffer buffer{};
    const std::string_view text{to_text(value, buffer)};
    if (type_of(value) != Property_type::text)
    {
        write(file, text);
        return;
    }
    // Quoted, with quotation marks doubled.
    write(file, "\"");
    std::string_view rest{text};
    while (!rest.empty())
    {
        const std::size_t quote{rest.find('"')};
        const std::size_t length{(quote == std::string_view::npos) ? rest.size() : (quote + 1U)};
        write(file, rest.substr(0U, length));
        write(file, (quote == std::string_view::npos) ? "" : "\"");
        rest.remove_prefix(length);
    }
    write(file, "\"");
}

std::string_view Run_log::component_name(const Component_id id) const noexcept
{
    const std::size_t index{id.value};
    std::string_view name{"framework"};
    if (index > 0U)
    {
        name = (index <= settings_.component_names.size()) ? std::string_view{settings_.component_names[index - 1U]}
                                                           : std::string_view{"unknown"};
    }
    return name;
}

} // namespace GAF
