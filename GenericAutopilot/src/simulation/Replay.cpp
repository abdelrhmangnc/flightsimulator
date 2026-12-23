// Replay of recorded data.
#include <GAF/components/Hosts.h>
#include <GAF/configuration/Configuration_snapshot.h>
#include <GAF/properties/Recording_format.h>
#include <GAF/simulation/Replay.h>

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <utility>

namespace GAF::Simulation
{
namespace
{

// Removes and returns the text up to the separator, or all of it.
std::string_view take(std::string_view& text, const char separator) noexcept
{
    const std::size_t end{std::min(text.find(separator), text.size())};
    const std::string_view part{text.substr(0U, end)};
    text.remove_prefix(std::min(end + 1U, text.size()));
    return part;
}

struct Row
{
    std::string_view path{};
    Unit unit{};
    Property_type type{Property_type::real64};
    Sample<Property_value> sample{};
};

constexpr std::size_t type_column{2U};
constexpr std::array<Property_type, 3> replayed_types{
    {Property_type::real64, Property_type::vector3, Property_type::attitude}};
using Fields = std::array<std::string_view, recording_column_count>;

// Text values may contain commas, so only the columns before the value are reliable for other types.
Fields split(std::string_view line) noexcept
{
    Fields fields{};
    for (std::string_view& field : fields)
    {
        field = take(line, ',');
    }
    return fields;
}

Result<Row> parse_row(const Fields& fields, const Property_type value_type) noexcept
{
    const auto [time_text, path, type, symbol, value_text, quality_text] = fields;
    const Result<Property_value> time{parse_value(Property_type::int64, time_text)};
    const Result<Property_value> value{parse_value(value_type, value_text)};
    const Result<Unit> unit{find_unit(symbol)};
    if (!time.is_ok() || !value.is_ok() || !unit.is_ok() || !is_si(unit.value()) || !is_valid_path(path))
    {
        return Result<Row>{Status_code::invalid_argument};
    }
    Row row{path, unit.value(), value_type, {}};
    row.sample.time = Time_point::from_ns(std::get<std::int64_t>(time.value()));
    row.sample.value = value.value();
    bool is_known{false};
    for (const Quality quality : {Quality::never_written, Quality::valid, Quality::stale, Quality::invalid})
    {
        if (to_text(quality) == quality_text)
        {
            row.sample.quality = quality;
            is_known = true;
        }
    }
    return is_known ? Result<Row>{row} : Result<Row>{Status_code::invalid_argument};
}

// Adds one sample for each element of the value.
void append(std::vector<Sample<float64>>& samples, const Sample<Property_value>& sample)
{
    const auto add = [&samples, &sample](const float64 element)
    {
        samples.push_back({element, sample.time, sample.quality});
    };
    if (const float64* const number = std::get_if<float64>(&sample.value); number != nullptr)
    {
        add(*number);
    }
    else if (const Vector3_value* const vector = std::get_if<Vector3_value>(&sample.value); vector != nullptr)
    {
        for (const float64 element : elements(*vector))
        {
            add(element);
        }
    }
    else
    {
        for (const float64 element : elements(std::get<Attitude_value>(sample.value)))
        {
            add(element);
        }
    }
}

std::string channel_name(const std::string_view path)
{
    std::string name{path.substr(1U)};
    std::replace(name.begin(), name.end(), '/', '-');
    return name;
}

} // namespace

Result<std::vector<Recorded_channel>>
parse_recording(const std::string_view csv, const std::string& file, Configuration_report& report)
{
    using Channels = Result<std::vector<Recorded_channel>>;
    std::string_view rest{csv};
    if (take(rest, '\n') != recording_header)
    {
        report.push_back({Status_code::invalid_configuration, {file, 1}, "not a property log: unexpected header"});
        return Channels{Status_code::invalid_configuration};
    }
    const std::size_t issues_before{report.size()};
    const auto fail = [&report, &file](const std::int64_t line, const std::string& message)
    {
        report.push_back({Status_code::invalid_configuration, {file, line}, message});
    };

    std::vector<Recorded_channel> channels{};
    std::vector<std::string> paths{}; // property path of each channel
    std::map<std::string, std::size_t> index{};
    std::int64_t line{1};
    while (!rest.empty())
    {
        ++line;
        const Fields fields{split(take(rest, '\n'))};
        const auto type = std::find_if(replayed_types.begin(), replayed_types.end(),
                                       [&fields](const Property_type t) { return fields[type_column] == to_text(t); });
        if (type != replayed_types.end())
        {
            const Result<Row> row{parse_row(fields, *type)};
            if (row.is_ok())
            {
                const std::string name{channel_name(row.value().path)};
                const auto entry = index.emplace(name, channels.size());
                if (entry.second)
                {
                    channels.push_back({name, row.value().unit, *type, {}});
                    paths.emplace_back(row.value().path);
                }
                Recorded_channel& channel{channels[entry.first->second]};
                if (paths[entry.first->second] != row.value().path)
                {
                    fail(line, "two properties give the same channel name '" + name + "'");
                }
                else if (channel.type != *type)
                {
                    fail(line, "channel '" + name + "' changes its type");
                }
                else if (!is_same_dimension(channel.unit, row.value().unit))
                {
                    fail(line, "channel '" + name + "' changes its unit");
                }
                else if (!channel.samples.empty() && (row.value().sample.time.ns() < channel.samples.back().time.ns()))
                {
                    fail(line, "channel '" + name + "' goes back in time");
                }
                else
                {
                    append(channel.samples, row.value().sample);
                }
            }
            else
            {
                fail(line, "malformed row");
            }
        }
    }
    if ((report.size() == issues_before) && channels.empty())
    {
        fail(line, "contains no float64, vector3, or attitude data");
    }
    return (report.size() == issues_before) ? Channels{std::move(channels)}
                                            : Channels{Status_code::invalid_configuration};
}

Replay_sensor::Replay_sensor(std::shared_ptr<const std::vector<Recorded_channel>> recording)
    : recording_{std::move(recording)}, next_(recording_->size(), 0U)
{
    for (const Recorded_channel& channel : *recording_)
    {
        descriptors_.push_back({channel.name, channel.unit, std::numeric_limits<float64>::lowest(),
                                std::numeric_limits<float64>::max(), channel.type});
    }
}

Span<const HAL::Channel_descriptor> Replay_sensor::channels() const noexcept
{
    return Span<const HAL::Channel_descriptor>{descriptors_.data(), descriptors_.size()};
}

Status Replay_sensor::reset() noexcept
{
    std::fill(next_.begin(), next_.end(), 0U);
    return Status{};
}

Status Replay_sensor::poll(const Time_point now, const Span<Sample<float64>> samples) noexcept
{
    std::size_t target{0U};
    for (std::size_t i{0U}; i < next_.size(); ++i)
    {
        const std::vector<Sample<float64>>& recorded{(*recording_)[i].samples};
        const std::size_t width{element_count((*recording_)[i].type)};
        while (((next_[i] * width) < recorded.size()) && (recorded[next_[i] * width].time.ns() <= now.ns()))
        {
            ++next_[i];
        }
        for (std::size_t element{0U}; element < width; ++element)
        {
            samples[target] = (next_[i] > 0U) ? recorded[((next_[i] - 1U) * width) + element] : Sample<float64>{};
            ++target;
        }
    }
    return Status{};
}

Status register_replays(Component_registry& registry,
                        HAL::File_system& files,
                        const std::string& directory,
                        System_description& system,
                        Configuration_report& report)
{
    const std::size_t issues_before{report.size()};
    for (const Replay_description& replay : system.simulation.replays)
    {
        const std::string path{directory + replay.file};
        const Result<std::string> content{files.read_all(path)};
        if (!content.is_ok())
        {
            report.push_back({content.status().code(), replay.where, "cannot read replay file " + path});
        }
        else
        {
            system.input_files.push_back(describe_file(path, content.value()));
            Result<std::vector<Recorded_channel>> recording{parse_recording(content.value(), path, report)};
            if (recording.is_ok())
            {
                const auto shared = std::make_shared<const std::vector<Recorded_channel>>(std::move(recording.value()));
                const Status status{register_sensor(registry, "replay." + replay.id,
                                                    [shared] { return std::make_unique<Replay_sensor>(shared); })};
                if (!status.is_ok())
                {
                    report.push_back({status.code(), replay.where, "cannot register replay '" + replay.id + "'"});
                }
            }
        }
    }
    return (report.size() == issues_before) ? Status{} : Status{Status_code::invalid_configuration};
}

} // namespace GAF::Simulation
