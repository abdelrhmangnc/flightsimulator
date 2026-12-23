// Loads a small valid system, then checks that each kind of mistake is reported with its file,
// line, and code. Every case changes one thing in the valid system.
#include <GAF/configuration/Configuration_validator.h>
#include <GAF/configuration_xml/Configuration_loader.h>
#include <GAF/desktop/Desktop_file_system.h>

#include <Test_descriptors.h>
#include <gtest/gtest.h>

#include <map>

using namespace GAF;

namespace
{

const std::string schema_directory{GAF_SCHEMA_DIRECTORY};

// Configuration files come from memory, and schemas from the repository.
class Memory_file_system final : public HAL::File_system
{
public:
    Result<std::string> read_all(const std::string& path) override
    {
        const auto found = files.find(path);
        return (found != files.end()) ? Result<std::string>{found->second} : desktop_.read_all(path);
    }
    std::map<std::string, std::string> files{};

private:
    Desktop::Desktop_file_system desktop_{};
};

std::map<std::string, std::string> valid_files()
{
    return {
        {"cfg/system.xml", R"(<?xml version="1.0"?>
<system schema-version="1.0" name="demo" base-rate-hz="100">
  <include category="properties" file="properties.xml"/>
  <include category="components" file="components.xml"/>
  <include category="vehicle" file="vehicle.xml"/>
  <include category="simulation" file="simulation.xml"/>
  <include category="logging" file="logging.xml"/>
  <include category="diagnostics" file="diagnostics.xml"/>
  <include category="communication" file="communication.xml"/>
</system>
)"},
        {"cfg/properties.xml", R"(<properties schema-version="1.0">
  <property path="/demo/raw" type="float64" unit="m" default="0" min="-5" max="5"/>
  <property path="/demo/smooth" type="float64" unit="m" default="0"/>
  <property path="/demo/reset" type="bool" default="false" access="external"/>
  <property path="/demo/angle" type="float64" unit="rad" default="0" access="constant"/>
</properties>
)"},
        {"cfg/components.xml", R"(<components schema-version="1.0">
  <parameter-set id="slow">
    <parameter name="time-constant" value="500" unit="ms"/>
    <parameter name="order" value="2"/>
  </parameter-set>
  <component id="source" type="test.source" rate-hz="100">
    <output port="out" property="/demo/raw"/>
  </component>
  <component id="filter" type="test.filter" rate-hz="50" phase-ticks="1" budget-us="200" on-fault="isolate-component">
    <use-parameters ref="slow"/>
    <parameter name="order" value="3"/>
    <input port="in" property="/demo/raw" max-age-ms="20"/>
    <input port="reset" property="/demo/reset" delayed="true"/>
    <output port="out" property="/demo/smooth"/>
    <after ref="source"/>
  </component>
</components>
)"},
        {"cfg/vehicle.xml", R"(<vehicle schema-version="1.0" id="rover-1" type="rover">
  <sensor id="imu" type="mock.imu"><channel name="heading" unit="deg" min="-180" max="180"/></sensor>
  <actuator id="steering" type="mock.servo"><channel name="angle" unit="deg" min="-30" max="30"/></actuator>
</vehicle>
)"},
        {"cfg/simulation.xml", R"(<simulation schema-version="1.0" clock="simulated" duration-ms="1500">
  <replay id="run" file="data/run.csv"/>
</simulation>
)"},
        {"cfg/logging.xml", R"(<logging schema-version="1.0" min-severity="warning" queue-capacity="64">
  <record property="/demo/smooth" rate-hz="10"/>
</logging>
)"},
        {"cfg/diagnostics.xml", R"(<diagnostics schema-version="1.0" max-deadline-overruns="5"/>)"},
        {"cfg/communication.xml", R"(<communication schema-version="1.0">
  <channel id="link" type="loopback" capacity-bytes="256"/>
</communication>
)"},
    };
}

struct Outcome
{
    Configuration_report report{};
    std::optional<System_description> system{};
};

Outcome load(Memory_file_system& files)
{
    Outcome outcome{};
    Result<System_description> loaded{load_configuration(files, "cfg/system.xml", schema_directory, outcome.report)};
    if (loaded.is_ok() && validate(loaded.value(), Testing::make_catalog(), outcome.report).is_ok())
    {
        outcome.system = loaded.value();
    }
    EXPECT_EQ(outcome.system.has_value(), outcome.report.empty()) << "failure and report must agree";
    return outcome;
}

std::string all_text(const Configuration_report& report)
{
    std::string text{};
    for (const Configuration_issue& issue : report)
    {
        text += to_text(issue) + "\n";
    }
    return text;
}

struct Mistake
{
    const char* name;
    const char* file;
    const char* from; // replaced once
    const char* to;
    std::int64_t line;
    Status_code code;
    const char* message; // expected part of the message
};

class Configuration_mistake : public testing::TestWithParam<Mistake>
{
};

} // namespace

TEST(Loader, ReadsEveryCategory)
{
    Memory_file_system files{};
    files.files = valid_files();
    const Outcome outcome{load(files)};
    ASSERT_TRUE(outcome.system.has_value()) << all_text(outcome.report);
    const System_description& system{*outcome.system};

    EXPECT_EQ(system.name, "demo");
    EXPECT_EQ(system.base_rate_hz, 100);
    ASSERT_EQ(system.properties.size(), 4U);
    EXPECT_EQ(system.properties[0].definition.unit.symbol, "m");
    EXPECT_EQ(system.properties[0].definition.minimum, -5.0);
    EXPECT_EQ(system.properties[2].definition.access, Access::external_write);
    EXPECT_EQ(system.properties[3].definition.access, Access::constant);

    ASSERT_EQ(system.components.size(), 2U);
    const Component_description& filter{system.components[1]};
    EXPECT_EQ(filter.rate_hz, 50);
    EXPECT_EQ(filter.phase_ticks, 1);
    EXPECT_EQ(filter.budget.ns(), 200'000);
    EXPECT_EQ(filter.on_fault, Fault_policy::isolate_component);
    EXPECT_EQ(filter.inputs[0].max_age.ns(), 20'000'000);
    EXPECT_FALSE(filter.inputs[0].delayed);
    EXPECT_TRUE(filter.inputs[1].delayed);
    EXPECT_EQ(filter.order[0].after, "source");
    EXPECT_EQ(filter.where.line, 9);

    ASSERT_TRUE(system.vehicle.has_value());
    EXPECT_EQ(system.vehicle->type, "rover");
    EXPECT_NEAR(system.vehicle->sensors[0].channels[0].maximum, 3.14159265358979, 1.0e-12);
    EXPECT_TRUE(is_si(system.vehicle->actuators[0].channels[0].unit));
    EXPECT_EQ(system.vehicle->actuators[0].channels[0].unit.symbol, "rad"); // given in "deg"
    EXPECT_EQ(system.simulation.duration.ns(), 1'500'000'000);
    EXPECT_EQ(system.simulation.replays[0].file, "data/run.csv");
    EXPECT_EQ(system.logging.minimum_severity, Severity::warning);
    EXPECT_EQ(system.logging.queue_capacity, 64);
    EXPECT_EQ(system.logging.output_directory, "log");
    EXPECT_EQ(system.diagnostics.max_deadline_overruns, 5);
    EXPECT_EQ(system.diagnostics.event_queue_capacity, 256);
    EXPECT_EQ(system.channels[0].capacity_bytes, 256);
}

TEST(Loader, OwnParametersOverrideParameterSets)
{
    Memory_file_system files{};
    files.files = valid_files();
    const Outcome outcome{load(files)};
    ASSERT_TRUE(outcome.system.has_value());
    Configuration_report report{};
    const auto parameters = resolve_parameters(outcome.system->components[1], Testing::filter_type, report);
    ASSERT_TRUE(parameters.is_ok());
    EXPECT_EQ(parameters.value().get<std::int32_t>("order").value(), 3);
    EXPECT_DOUBLE_EQ(parameters.value().get<float64>("time-constant").value(), 0.5);
}

TEST(Loader, ReportsEveryProblemAcrossFiles)
{
    Memory_file_system files{};
    files.files = valid_files();
    files.files["cfg/properties.xml"] = "<properties schema-version=\"1.0\"><property/></properties>";
    files.files["cfg/logging.xml"] = "<logging";
    files.files.erase("cfg/diagnostics.xml");
    const Outcome outcome{load(files)};
    const std::string text{all_text(outcome.report)};
    EXPECT_NE(text.find("cfg/properties.xml:1"), std::string::npos) << text;
    EXPECT_NE(text.find("cfg/logging.xml:1"), std::string::npos) << text;
    EXPECT_NE(text.find("cfg/diagnostics.xml: cannot read file: not found"), std::string::npos) << text;
}

TEST(Loader, MissingRootOrSchemasAreReported)
{
    Memory_file_system files{};
    Configuration_report report{};
    EXPECT_FALSE(load_configuration(files, "cfg/none.xml", schema_directory, report).is_ok());
    ASSERT_EQ(report.size(), 1U);
    EXPECT_EQ(report[0].code, Status_code::not_found);
    report.clear();
    files.files = valid_files();
    EXPECT_FALSE(load_configuration(files, "cfg/system.xml", "/nowhere", report).is_ok());
    EXPECT_NE(all_text(report).find("/nowhere/system.xsd"), std::string::npos);
}

// The schemas are part of the installation, so damage to them must not pass unnoticed either.
TEST(Loader, DamagedSchemasAreReported)
{
    const std::string included{schema_directory + "/common.xsd"};
    const std::string including{schema_directory + "/system.xsd"};
    const std::string empty_schema{"<xs:schema xmlns:xs=\"http://www.w3.org/2001/XMLSchema\"/>"};
    const std::vector<std::pair<std::string, std::string>> cases{
        {included, "not XML"},
        {included, empty_schema}, // the types that system.xsd needs are missing
        {included, std::string(17U * 1024U * 1024U, ' ')},
        {including, "<not-a-schema/>"},
        {including, empty_schema}, // does not declare the element
    };
    for (const auto& damaged : cases)
    {
        Memory_file_system files{};
        files.files = valid_files();
        files.files[damaged.first] = damaged.second;
        Configuration_report report{};
        EXPECT_FALSE(load_configuration(files, "cfg/system.xml", schema_directory, report).is_ok());
        EXPECT_FALSE(report.empty()) << damaged.first << ": " << damaged.second.substr(0U, 60U);
    }
}

TEST(Loader, SurvivesTruncationAtEveryByte)
{
    std::map<std::string, std::string> valid{valid_files()};
    // One category keeps this fast: every load compiles the schemas again.
    valid["cfg/system.xml"] = "<system schema-version=\"1.0\" name=\"demo\" base-rate-hz=\"100\">"
                              "<include category=\"components\" file=\"components.xml\"/></system>\n";
    for (const char* const name : {"cfg/system.xml", "cfg/components.xml"})
    {
        const std::string content{valid.at(name)};
        Memory_file_system files{};
        files.files = valid;
        // The file ends with '>' and a newline. Without only the newline it is still valid.
        for (std::size_t length{0U}; length + 2U <= content.size(); ++length)
        {
            files.files[name] = content.substr(0U, length);
            Configuration_report report{};
            ASSERT_FALSE(load_configuration(files, "cfg/system.xml", schema_directory, report).is_ok()) << length;
            ASSERT_FALSE(report.empty());
        }
    }
}

// Nothing may be refused without a reason, or crash. (Some changes, as in a name, leave a valid file.)
TEST(Loader, SurvivesDamageAtEveryByte)
{
    std::map<std::string, std::string> valid{valid_files()};
    valid["cfg/system.xml"] = "<system schema-version=\"1.0\" name=\"demo\" base-rate-hz=\"100\">"
                              "<include category=\"components\" file=\"components.xml\"/></system>\n";
    const std::string& content{valid.at("cfg/components.xml")};
    const std::string damage{"<\"9\0\xFF", 5U};
    std::int64_t refused{0};
    for (std::size_t i{0U}; i < content.size(); ++i)
    {
        Memory_file_system files{};
        files.files = valid;
        files.files["cfg/components.xml"][i] = damage[i % damage.size()];
        Configuration_report report{};
        const Result<System_description> loaded{load_configuration(files, "cfg/system.xml", schema_directory, report)};
        ASSERT_EQ(loaded.is_ok(), report.empty()) << i;
        refused += loaded.is_ok() ? 0 : 1;
        if (loaded.is_ok())
        {
            const Status checked{validate(loaded.value(), Testing::make_catalog(), report)};
            ASSERT_EQ(checked.is_ok(), report.empty()) << i;
        }
    }
    EXPECT_GT(refused, static_cast<std::int64_t>(content.size()) / 2);
}

TEST_P(Configuration_mistake, IsReportedWhereItIs)
{
    const Mistake& mistake{GetParam()};
    Memory_file_system files{};
    files.files = valid_files();
    std::string& content{files.files.at(mistake.file)};
    const std::size_t position{content.find(mistake.from)};
    ASSERT_NE(position, std::string::npos) << "the test no longer matches the valid file";
    content.replace(position, std::string{mistake.from}.size(), mistake.to);

    const Outcome outcome{load(files)};
    bool found{false};
    for (const Configuration_issue& issue : outcome.report)
    {
        found = found || ((issue.where.file == mistake.file) && (issue.where.line == mistake.line) &&
                          (issue.code == mistake.code) && (issue.message.find(mistake.message) != std::string::npos));
    }
    EXPECT_TRUE(found) << "reported instead:\n" << all_text(outcome.report);
}

namespace
{
constexpr const char* sys{"cfg/system.xml"};
constexpr const char* prop{"cfg/properties.xml"};
constexpr const char* comp{"cfg/components.xml"};
constexpr auto invalid = Status_code::invalid_configuration;

// clang-format off
const Mistake mistakes[]{
    // Parsing
    {"MalformedXml", comp, "</components>", "</component>", 17, invalid, "malformed XML"},
    {"Dtd", prop, "<properties ", "<!DOCTYPE properties [<!ENTITY x \"y\">]><properties ", 0, Status_code::permission_denied, "DTD"},
    // Schema
    {"WrongVersion", comp, "schema-version=\"1.0\"", "schema-version=\"9.9\"", 1, invalid, "9.9"},
    {"MissingAttribute", comp, " type=\"test.source\"", "", 6, invalid, "'type' is required"},
    {"UnknownAttribute", comp, "rate-hz=\"100\"", "rate-hz=\"100\" color=\"red\"", 6, invalid, "color"},
    {"UnknownElement", comp, "<after ref=\"source\"/>", "<before ref=\"source\"/>", 15, invalid, "before"},
    {"ZeroRate", comp, "rate-hz=\"100\"", "rate-hz=\"0\"", 6, invalid, "'0'"},
    {"BadIdentifier", comp, "id=\"source\"", "id=\"Source\"", 6, invalid, "Source"},
    {"BadPath", prop, "/demo/raw", "/demo//raw", 2, invalid, "/demo//raw"},
    {"DuplicateIdInFile", comp, "id=\"filter\"", "id=\"source\"", 9, invalid, "Duplicate key"},
    {"UnknownPropertyType", prop, "type=\"bool\"", "type=\"float32\"", 4, invalid, "float32"},
    // Loading
    {"EscapesDirectory", sys, "\"logging.xml\"", "\"../logging.xml\"", 7, Status_code::permission_denied, "outside"},
    {"CategoryTwice", sys, "category=\"logging\" file=\"logging.xml\"/>", "category=\"logging\" file=\"logging.xml\"/><include category=\"logging\" file=\"b.xml\"/>", 7, Status_code::already_exists, "only once"},
    {"UnknownUnit", prop, "unit=\"m\"", "unit=\"furlong\"", 2, Status_code::unit_mismatch, "furlong"},
    {"BadDefault", prop, "default=\"false\"", "default=\"maybe\"", 4, Status_code::invalid_argument, "maybe"},
    {"NonFiniteBound", prop, "max=\"5\"", "max=\"INF\"", 2, Status_code::not_finite, "INF"},
    {"UnknownParameterSet", comp, "ref=\"slow\"", "ref=\"fast\"", 10, Status_code::not_found, "fast"},
    // Properties
    {"PropertyNotSi", prop, "unit=\"rad\"", "unit=\"deg\"", 5, Status_code::unit_mismatch, "not an SI unit"},
    {"DefaultOutOfBounds", prop, "default=\"0\" min", "default=\"9\" min", 2, Status_code::out_of_range, "bounds"},
    {"VectorTooShort", prop, "type=\"bool\" default=\"false\"", "type=\"vector3\" default=\"1 2\"", 4, Status_code::invalid_argument, "not a valid vector3"},
    {"NotAUnitQuaternion", prop, "type=\"bool\" default=\"false\"", "type=\"attitude\" default=\"1 1 0 0\"", 4, Status_code::out_of_range, "not a valid attitude"},
    {"MalformedFrame", prop, "type=\"bool\" default=\"false\"", "type=\"vector3\" frame=\"NED\" default=\"0 0 0\"", 4, invalid, "NED"},
    {"FrameOnNumber", prop, "unit=\"rad\"", "unit=\"rad\" frame=\"ned\"", 5, Status_code::frame_mismatch, "other than vector3"},
    {"BoundsOnAttitude", prop, "type=\"bool\" default=\"false\"", "type=\"attitude\" min=\"0\" default=\"1 0 0 0\"", 4, Status_code::invalid_argument, "not allowed for this type"},
    // Components
    {"UnknownType", comp, "test.source", "test.nothing", 6, Status_code::not_found, "test.nothing"},
    {"UnknownParameter", comp, "name=\"order\" value=\"3\"", "name=\"colour\" value=\"3\"", 11, Status_code::not_found, "colour"},
    {"MissingParameter", comp, "<use-parameters ref=\"slow\"/>", "", 9, Status_code::not_found, "'time-constant' is required"},
    {"ParameterOutOfRange", comp, "value=\"3\"", "value=\"5\"", 11, Status_code::out_of_range, "'5'"},
    {"ParameterWrongType", comp, "value=\"3\"", "value=\"3.5\"", 11, Status_code::invalid_argument, "not a valid int32"},
    {"ParameterWrongUnit", comp, "unit=\"ms\"", "unit=\"m\"", 3, Status_code::unit_mismatch, "'s' is expected"},
    {"UnknownPort", comp, "port=\"reset\"", "port=\"stop\"", 13, Status_code::not_found, "'stop' does not exist"},
    {"RequiredPortMissing", comp, "<input port=\"in\" property=\"/demo/raw\" max-age-ms=\"20\"/>", "", 9, Status_code::not_found, "'in' is required"},
    {"PortConnectedTwice", comp, "port=\"reset\" property=\"/demo/reset\"", "port=\"in\" property=\"/demo/raw\"", 13, Status_code::already_exists, "twice"},
    {"UndefinedProperty", comp, "property=\"/demo/reset\"", "property=\"/demo/none\"", 13, Status_code::not_found, "/demo/none"},
    {"TypeMismatch", comp, "port=\"in\" property=\"/demo/raw\"", "port=\"in\" property=\"/demo/reset\"", 12, Status_code::type_mismatch, "bool"},
    {"UnitMismatch", comp, "port=\"in\" property=\"/demo/raw\"", "port=\"in\" property=\"/demo/angle\"", 12, Status_code::unit_mismatch, "'rad'"},
    {"TwoWriters", comp, "property=\"/demo/smooth\"", "property=\"/demo/raw\"", 14, Status_code::already_exists, "already written by component 'source'"},
    {"WritesConstant", comp, "property=\"/demo/smooth\"", "property=\"/demo/angle\"", 14, Status_code::permission_denied, "cannot write"},
    {"NoWriter", comp, "<output port=\"out\" property=\"/demo/raw\"/>", "", 12, Status_code::unavailable_data, "no component writes"},
    // Scheduling
    {"RateDoesNotDivide", comp, "rate-hz=\"50\"", "rate-hz=\"30\"", 9, invalid, "does not divide"},
    {"PhaseTooLarge", comp, "phase-ticks=\"1\"", "phase-ticks=\"2\"", 9, Status_code::out_of_range, "phase"},
    {"BudgetTooLong", comp, "budget-us=\"200\"", "budget-us=\"10001\"", 9, Status_code::out_of_range, "budget"},
    {"UnknownPredecessor", comp, "<after ref=\"source\"/>", "<after ref=\"nobody\"/>", 15, Status_code::not_found, "nobody"},
    {"Cycle", comp, "<after ref=\"source\"/>", "<after ref=\"filter\"/>", 9, invalid, "cycle"},
    // Other categories
    {"RecordUndefined", "cfg/logging.xml", "/demo/smooth", "/demo/none", 2, Status_code::not_found, "/demo/none"},
    {"RecordRate", "cfg/logging.xml", "rate-hz=\"10\"", "rate-hz=\"30\"", 2, invalid, "does not divide"},
    {"ChannelBounds", "cfg/vehicle.xml", "min=\"-30\"", "min=\"31\"", 3, Status_code::out_of_range, "minimum above"},
    {"ReplayEscapes", "cfg/simulation.xml", "data/run.csv", "data/../../x", 2, Status_code::permission_denied, "outside"},
    {"LogEscapes", "cfg/logging.xml", "queue-capacity=\"64\"", "output-directory=\"..\"", 1, Status_code::permission_denied, ".."},
    {"BadClock", "cfg/simulation.xml", "\"simulated\"", "\"sundial\"", 1, invalid, "sundial"},
    {"BadCapacity", "cfg/communication.xml", "\"256\"", "\"0\"", 2, invalid, "'0'"},
    {"BadThreshold", "cfg/diagnostics.xml", "\"5\"", "\"-5\"", 1, invalid, "-5"},
};
// clang-format on
} // namespace

INSTANTIATE_TEST_SUITE_P(All,
                         Configuration_mistake,
                         testing::ValuesIn(mistakes),
                         [](const testing::TestParamInfo<Mistake>& mistake) { return mistake.param.name; });

TEST(Loader, FileOfTheWrongCategoryIsReported)
{
    Memory_file_system files{};
    files.files = valid_files();
    files.files["cfg/logging.xml"] = files.files["cfg/diagnostics.xml"];
    const Outcome outcome{load(files)};
    ASSERT_FALSE(outcome.report.empty());
    EXPECT_EQ(outcome.report[0].where.file, "cfg/logging.xml");
}

TEST(Loader, DuplicatesAcrossFilesAreReported)
{
    Memory_file_system files{};
    files.files = valid_files();
    std::string& root{files.files["cfg/system.xml"]};
    root.replace(root.find("</system>"), 9U,
                 "<include category=\"properties\" file=\"p2.xml\"/><include category=\"components\" "
                 "file=\"c2.xml\"/></system>");
    files.files["cfg/p2.xml"] = files.files["cfg/properties.xml"];
    files.files["cfg/c2.xml"] = files.files["cfg/components.xml"];
    Configuration_report report{};
    EXPECT_FALSE(load_configuration(files, "cfg/system.xml", schema_directory, report).is_ok());
    EXPECT_NE(all_text(report).find("cfg/c2.xml:2: parameter set 'slow' is already defined"), std::string::npos)
        << all_text(report);

    std::string& second{files.files["cfg/c2.xml"]};
    second.replace(second.find("id=\"slow\""), 9U, "id=\"slo2\"");
    const Outcome outcome{load(files)};
    const std::string text{all_text(outcome.report)};
    EXPECT_NE(text.find("cfg/p2.xml:2: property '/demo/raw' is already defined"), std::string::npos) << text;
    EXPECT_NE(text.find("cfg/c2.xml:6: component id 'source' is already used"), std::string::npos) << text;
}

TEST(DesktopFileSystem, ReportsWhatCannotBeRead)
{
    Desktop::Desktop_file_system files{};
    EXPECT_TRUE(files.read_all(schema_directory + "/common.xsd").is_ok());
    EXPECT_EQ(files.read_all(schema_directory + "/none.xsd").status().code(), Status_code::not_found);
    EXPECT_EQ(files.read_all(schema_directory).status().code(), Status_code::not_found); // a directory
}
