// Private wrapper around libxml2. No libxml2 type is visible outside this directory.
#ifndef GAF_CONFIGURATION_XML_XML_DOCUMENT_H
#define GAF_CONFIGURATION_XML_XML_DOCUMENT_H

#include <GAF/configuration/Configuration_report.h>
#include <GAF/hal/File_system.h>

#include <libxml/tree.h>
#include <libxml/xmlschemas.h>

#include <memory>
#include <optional>

namespace GAF::XML
{

struct Document_deleter
{
    void operator()(xmlDoc* document) const noexcept;
};
using Document = std::unique_ptr<xmlDoc, Document_deleter>;

struct Schema_deleter
{
    void operator()(xmlSchema* schema) const noexcept;
};

// Reads and parses a file. Documents with a DTD are rejected. Null on failure, which is reported.
Document parse_file(HAL::File_system& files, const std::string& path, Configuration_report& report);

class Schema
{
public:
    // Loads a schema and the schemas it includes, all from the same directory. Reports failures.
    static std::optional<Schema>
    load(HAL::File_system& files, const std::string& directory, const std::string& name, Configuration_report& report);

    // Adds every violation to the report. Returns true if there are none.
    bool validate(xmlDoc& document, const std::string& path, Configuration_report& report) const;

private:
    Schema() = default;
    // Declared first because the compiled schema refers to it and must be destroyed before it.
    Document source_{};
    std::unique_ptr<xmlSchema, Schema_deleter> compiled_{};
};

// View of an element. Valid as long as its document.
class Element
{
public:
    Element(const xmlNode& node, const std::string& file) : node_{&node}, file_{&file}
    {
    }
    bool is(std::string_view name) const noexcept;
    Source_location where() const;
    // Absent if the attribute is not present.
    std::optional<std::string> find(const char* name) const;
    // Empty if the attribute is not present.
    std::string text(const char* name) const;
    std::vector<Element> children(std::string_view name) const;

private:
    const xmlNode* node_;
    const std::string* file_;
};

// Precondition: the document has been validated, so it has a root element.
Element root_of(const xmlDoc& document, const std::string& file);

} // namespace GAF::XML

#endif
