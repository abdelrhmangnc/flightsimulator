// Translates validated XML elements into a System_description.
#include <XML_document.h>

#include <GAF/configuration/Configuration_snapshot.h>
#include <GAF/configuration_xml/Configuration_loader.h>

#include <algorithm>
#include <array>
#include <map>
#include <set>

namespace GAF
{
namespace
{

using XML::Element;

constexpr std::int64_t ns_per_ms{1'000'000};
constexpr std::int64_t ns_per_us{1'000};

struct Parameter_set_description
{
    std::vector<Parameter_setting> parameters{};
    Source_location where{};
};

// A reference from a component to a parameter set, resolved after every file has been read.
struct Parameter_set_use
{
    std::size_t component{0U};
    std::string set{};
    Source_location where{};
};

// Passes reads through and remembers what was read.
class Remembering_file_system final : public HAL::File_system
{
public:
    explicit Remembering_file_system(HAL::File_system& files) : files_{files}
    {
    }
    Result<std::string> read_all(const std::string& path) override
    {
        Result<std::string> content{files_.read_all(path)};
        if (content.is_ok())
        {
            input_files.push_back(describe_file(path, content.value()));
        }
        return content;
    }
    std::vector<Input_file> input_files{};

private:
    HAL::File_system& files_;
};

class Loader
{
public:
    Loader(HAL::File_system& files, const std::string& schema_directory, Configuration_report& report)
        : files_{files}, configuration_files_{files}, schema_directory_{schema_directory}, report_{report}
    {
    }

    System_description load(const std::string& root_file)
    {
        const std::size_t separator{root_file.rfind('/')};
        const std::string directory{(separator == std::string::npos) ? "" : root_file.substr(0U, separator + 1U)};
        const XML::Document document{read(root_file, "system")};
        if (document != nullptr)
        {
            const Element root{XML::root_of(*document, root_file)};
            system_.name = root.text("name");
            system_.base_rate_hz = integer(root, "base-rate-hz", 1);
            for (const Element& include : root.children("include"))
            {
                load_include(include, directory);
            }
            apply_parameter_sets();
        }
        system_.input_files = std::move(configuration_files_.input_files);
        return std::move(system_);
    }

private:
    struct Category
    {
        std::string_view name;
        bool repeatable;
        void (Loader::*read)(const Element&);
    };

    XML::Document read(const std::string& path, const std::string& schema_name)
    {
        auto schema = schemas_.find(schema_name);
        if (schema == schemas_.end())
        {
            // A schema that failed to load is remembered as absent, so it is reported once.
            schema =
                schemas_.emplace(schema_name, XML::Schema::load(files_, schema_directory_, schema_name, report_)).first;
        }
        XML::Document document{XML::parse_file(configuration_files_, path, report_)};
        const std::optional<XML::Schema>& rules{schema->second};
        bool is_valid{false};
        if (rules.has_value() && (document != nullptr))
        {
            is_valid = rules->validate(*document, path, report_);
        }
        if (!is_valid)
        {
            document.reset();
        }
        return document;
    }

    void load_include(const Element& include, const std::string& directory)
    {
        static constexpr std::array<Category, 7> categories{{
            {"properties", true, &Loader::read_properties},
            {"components", true, &Loader::read_components},
            {"vehicle", false, &Loader::read_vehicle},
            {"simulation", false, &Loader::read_simulation},
            {"logging", false, &Loader::read_logging},
            {"diagnostics", false, &Loader::read_diagnostics},
            {"communication", false, &Loader::read_communication},
        }};
        const std::string name{include.text("category")};
        const std::string file{include.text("file")};
        const auto category = std::find_if(categories.begin(), categories.end(),
                                           [&name](const Category& candidate) { return candidate.name == name; });
        if (category == categories.end())
        {
            add(Status_code::not_found, include, "unknown category '" + name + "'");
            return;
        }
        if (!categories_read_.insert(name).second && !category->repeatable)
        {
            add(Status_code::already_exists, include, "category '" + name + "' may be included only once");
        }
        if (!stays_inside(file))
        {
            add(Status_code::permission_denied, include, "file '" + file + "' is outside the configuration directory");
            return;
        }
        const std::string path{directory + file};
        const XML::Document document{read(path, name)};
        if (document != nullptr)
        {
            (this->*(category->read))(XML::root_of(*document, path));
        }
    }

    static bool stays_inside(const std::string& path)
    {
        return ("/" + path + "/").find("/../") == std::string::npos;
    }

    void read_properties(const Element& root)
    {
        for (const Element& element : root.children("property"))
        {
            Property_declaration property{};
            property.where = element.where();
            Property_definition& definition{property.definition};
            definition.path = element.text("path");
            definition.description = element.text("description");
            definition.frame = element.text("frame");
            definition.type = property_type(element.text("type"));
            definition.unit = unit(element, "unit");
            definition.minimum = optional_real(element, "min");
            definition.maximum = optional_real(element, "max");
            const std::string access{element.text("access")};
            definition.access = (access == "constant")   ? Access::constant
                                : (access == "external") ? Access::external_write
                                                         : Access::owner_write;
            const std::string text{element.text("default")};
            const Result<Property_value> value{parse_value(definition.type, text)};
            if (value.is_ok())
            {
                definition.default_value = value.value();
                system_.properties.push_back(property);
            }
            else
            {
                add(value.status().code(), element,
                    "property '" + definition.path + "': default '" + text + "' is not a valid " +
                        std::string{to_text(definition.type)});
            }
        }
    }

    static Property_type property_type(const std::string& name)
    {
        Property_type result{Property_type::real64};
        for (const Property_type type :
             {Property_type::boolean, Property_type::int32, Property_type::uint32, Property_type::int64,
              Property_type::real64, Property_type::text, Property_type::vector3, Property_type::attitude})
        {
            if (to_text(type) == name)
            {
                result = type;
            }
        }
        return result;
    }

    void read_components(const Element& root)
    {
        for (const Element& element : root.children("parameter-set"))
        {
            const std::string id{element.text("id")};
            if (!parameter_sets_.emplace(id, Parameter_set_description{read_parameters(element), element.where()})
                     .second)
            {
                add(Status_code::already_exists, element, "parameter set '" + id + "' is already defined");
            }
        }
        for (const Element& element : root.children("component"))
        {
            Component_description component{};
            component.where = element.where();
            component.id = element.text("id");
            component.type = element.text("type");
            component.rate_hz = integer(element, "rate-hz", 1);
            component.phase_ticks = integer(element, "phase-ticks", 0);
            component.budget = Duration::from_ns(integer(element, "budget-us", 0) * ns_per_us);
            component.on_fault = (element.text("on-fault") == "isolate-component") ? Fault_policy::isolate_component
                                                                                   : Fault_policy::shut_down_system;
            component.parameters = read_parameters(element);
            component.inputs = read_connections(element, "input");
            component.outputs = read_connections(element, "output");
            for (const Element& after : element.children("after"))
            {
                component.order.push_back({after.text("ref"), after.where()});
            }
            for (const Element& use : element.children("use-parameters"))
            {
                parameter_set_uses_.push_back({system_.components.size(), use.text("ref"), use.where()});
            }
            system_.components.push_back(std::move(component));
        }
    }

    static std::vector<Parameter_setting> read_parameters(const Element& parent)
    {
        std::vector<Parameter_setting> parameters{};
        for (const Element& element : parent.children("parameter"))
        {
            parameters.push_back(
                {element.text("name"), element.text("value"), element.find("unit").value_or("1"), element.where()});
        }
        return parameters;
    }

    std::vector<Connection> read_connections(const Element& parent, const std::string_view direction)
    {
        std::vector<Connection> connections{};
        for (const Element& element : parent.children(direction))
        {
            Connection connection{};
            connection.where = element.where();
            connection.port = element.text("port");
            connection.property = element.text("property");
            connection.max_age = Duration::from_ns(integer(element, "max-age-ms", 0) * ns_per_ms);
            const std::string delayed{element.text("delayed")};
            connection.delayed = (delayed == "true") || (delayed == "1"); // both are valid xs:boolean
            connections.push_back(std::move(connection));
        }
        return connections;
    }

    // A component's own parameters win over those from sets. Two sets that give the same parameter
    // are left as duplicates, which validate() rejects as ambiguous.
    void apply_parameter_sets()
    {
        std::vector<std::set<std::string>> own_names(system_.components.size());
        for (std::size_t i{0U}; i < system_.components.size(); ++i)
        {
            for (const Parameter_setting& parameter : system_.components[i].parameters)
            {
                own_names[i].insert(parameter.name);
            }
        }
        for (const Parameter_set_use& use : parameter_set_uses_)
        {
            const auto set = parameter_sets_.find(use.set);
            if (set == parameter_sets_.end())
            {
                report_.push_back({Status_code::not_found, use.where, "unknown parameter set '" + use.set + "'"});
            }
            else
            {
                add_missing_parameters(set->second, own_names[use.component], system_.components[use.component]);
            }
        }
    }

    static void add_missing_parameters(const Parameter_set_description& set,
                                       const std::set<std::string>& own_names,
                                       Component_description& component)
    {
        for (const Parameter_setting& parameter : set.parameters)
        {
            if (own_names.count(parameter.name) == 0U)
            {
                component.parameters.push_back(parameter);
            }
        }
    }

    void read_vehicle(const Element& root)
    {
        Vehicle_description vehicle{};
        vehicle.where = root.where();
        vehicle.id = root.text("id");
        vehicle.type = root.text("type");
        vehicle.sensors = read_devices(root, "sensor");
        vehicle.actuators = read_devices(root, "actuator");
        system_.vehicle = std::move(vehicle);
    }

    std::vector<Device_description> read_devices(const Element& parent, const std::string_view kind)
    {
        std::vector<Device_description> devices{};
        for (const Element& element : parent.children(kind))
        {
            Device_description device{};
            device.where = element.where();
            device.id = element.text("id");
            device.type = element.text("type");
            for (const Element& child : element.children("channel"))
            {
                const Unit given{unit(child, "unit")};
                Channel_description channel{};
                channel.name = child.text("name");
                channel.minimum = to_si(given, optional_real(child, "min").value_or(0.0));
                channel.maximum = to_si(given, optional_real(child, "max").value_or(0.0));
                channel.unit = si_unit_for(given);
                device.channels.push_back(std::move(channel));
            }
            devices.push_back(std::move(device));
        }
        return devices;
    }

    void read_simulation(const Element& root)
    {
        system_.simulation.clock =
            (root.text("clock") == "wall-clock") ? Clock_mode::wall_clock : Clock_mode::simulated;
        system_.simulation.duration = Duration::from_ns(integer(root, "duration-ms", 0) * ns_per_ms);
        for (const Element& replay : root.children("replay"))
        {
            const std::string file{replay.text("file")};
            if (!stays_inside(file))
            {
                add(Status_code::permission_denied, replay,
                    "file '" + file + "' is outside the configuration directory");
            }
            system_.simulation.replays.push_back({replay.text("id"), file, replay.where()});
        }
    }

    void read_logging(const Element& root)
    {
        Logging_description& logging{system_.logging};
        logging.queue_capacity = integer(root, "queue-capacity", logging.queue_capacity);
        logging.output_directory = root.find("output-directory").value_or(logging.output_directory);
        if (!stays_inside(logging.output_directory))
        {
            add(Status_code::permission_denied, root, "output directory may not contain '..'");
        }
        const std::string severity_name{root.text("min-severity")};
        for (const Severity severity :
             {Severity::debug, Severity::info, Severity::warning, Severity::error, Severity::fatal})
        {
            if (to_text(severity) == severity_name)
            {
                logging.minimum_severity = severity;
            }
        }
        for (const Element& record : root.children("record"))
        {
            logging.recordings.push_back({record.text("property"), integer(record, "rate-hz", 1), record.where()});
        }
    }

    void read_diagnostics(const Element& root)
    {
        Diagnostics_description& diagnostics{system_.diagnostics};
        diagnostics.event_queue_capacity = integer(root, "event-queue-capacity", diagnostics.event_queue_capacity);
        diagnostics.external_write_capacity =
            integer(root, "external-write-capacity", diagnostics.external_write_capacity);
        diagnostics.max_deadline_overruns = integer(root, "max-deadline-overruns", diagnostics.max_deadline_overruns);
    }

    void read_communication(const Element& root)
    {
        for (const Element& channel : root.children("channel"))
        {
            system_.channels.push_back(
                {channel.text("id"), channel.text("type"), integer(channel, "capacity-bytes", 0), channel.where()});
        }
    }

    // The schema has already checked these numbers, but its number syntax is slightly wider than
    // parse_value()'s: it allows surrounding spaces, a leading '+', and INF. Anything parse_value()
    // refuses is reported rather than replaced silently.
    std::int32_t integer(const Element& element, const char* const name, const std::int32_t absent)
    {
        const std::optional<std::string> text{element.find(name)};
        std::int32_t result{absent};
        if (text.has_value())
        {
            const Result<Property_value> value{parse_value(Property_type::int32, *text)};
            if (value.is_ok())
            {
                result = std::get<std::int32_t>(value.value());
            }
            else
            {
                add_number_error(element, name, *text, value.status().code());
            }
        }
        return result;
    }

    std::optional<float64> optional_real(const Element& element, const char* const name)
    {
        const std::optional<std::string> text{element.find(name)};
        std::optional<float64> result{};
        if (text.has_value())
        {
            const Result<Property_value> value{parse_value(Property_type::real64, *text)};
            if (value.is_ok())
            {
                result = std::get<float64>(value.value());
            }
            else
            {
                add_number_error(element, name, *text, value.status().code());
            }
        }
        return result;
    }

    Unit unit(const Element& element, const char* const name)
    {
        const std::string symbol{element.find(name).value_or("1")};
        const Result<Unit> found{find_unit(symbol)};
        if (!found.is_ok())
        {
            add(Status_code::unit_mismatch, element, "unknown unit '" + symbol + "'");
        }
        return found.is_ok() ? found.value() : Unit{};
    }

    void
    add_number_error(const Element& element, const std::string& name, const std::string& text, const Status_code code)
    {
        add(code, element, "attribute '" + name + "': '" + text + "' is not a plain finite number");
    }

    void add(const Status_code code, const Element& element, std::string message)
    {
        report_.push_back({code, element.where(), std::move(message)});
    }

    HAL::File_system& files_; // for schemas
    Remembering_file_system configuration_files_;
    const std::string& schema_directory_;
    Configuration_report& report_;
    System_description system_{};
    std::map<std::string, std::optional<XML::Schema>> schemas_{};
    std::set<std::string> categories_read_{};
    std::map<std::string, Parameter_set_description> parameter_sets_{};
    std::vector<Parameter_set_use> parameter_set_uses_{};
};

} // namespace

Result<System_description> load_configuration(HAL::File_system& files,
                                              const std::string& root_file,
                                              const std::string& schema_directory,
                                              Configuration_report& report)
{
    const std::size_t issues_before{report.size()};
    System_description system{Loader{files, schema_directory, report}.load(root_file)};
    return (report.size() == issues_before) ? Result<System_description>{std::move(system)}
                                            : Result<System_description>{Status_code::invalid_configuration};
}

} // namespace GAF
