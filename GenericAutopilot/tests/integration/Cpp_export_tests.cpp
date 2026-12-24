// Configurations exported as C++, for devices that cannot read XML. Built once for each exported configuration.
#include <Cpp_export.h>
#include <GAF/configuration_xml/Configuration_loader.h>
#include <GAF/desktop/Desktop_file_system.h>

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>

using namespace GAF;

namespace GAF::Examples
{
System_description system_configuration(); // the exported code
}

namespace
{

std::string content(const std::string& path)
{
    std::ifstream file{path};
    std::ostringstream text{};
    text << file.rdbuf();
    return text.str();
}

TEST(Cpp_export_test, ExportedCodeGivesTheSameSystemAsTheXml)
{
    Desktop::Desktop_file_system files{};
    Configuration_report report{};
    const Result<System_description> loaded{
        load_configuration(files, GAF_XML_CONFIGURATION, GAF_SCHEMA_DIRECTORY, report)};
    ASSERT_TRUE(loaded.is_ok());
    const std::string from_xml{Examples::to_cpp(loaded.value())};
    EXPECT_EQ(from_xml, Examples::to_cpp(Examples::system_configuration()));
    // For the STM32 example this is the stored file, which must be exported again after a change to the XML.
    EXPECT_EQ(from_xml, content(GAF_EXPORTED_FILE));
}

TEST(Cpp_export_test, SpecialCharactersInTextAreKept)
{
    System_description system{};
    system.name = "a \"quoted\" \\ back\nslash";
    EXPECT_NE(Examples::to_cpp(system).find("system.name = \"a \\\"quoted\\\" \\\\ back\\nslash\";"),
              std::string::npos);
}

} // namespace
