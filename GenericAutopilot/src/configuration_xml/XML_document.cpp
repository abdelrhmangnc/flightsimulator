// Deviation DEV-7 (AV Rules 26, 28): conditional compilation for a libxml2 callback type.
// Deviation DEV-8 (AV Rule 182): pointer casts that libxml2's C interface requires.
#include <XML_document.h>

#include <GAF/core/Assertion.h>

#include <libxml/parser.h>
#include <libxml/xmlversion.h>

namespace GAF::XML
{
namespace
{

#if LIBXML_VERSION >= 21200
using Error_pointer = const xmlError*;
#else
using Error_pointer = xmlError*;
#endif

struct Parser_deleter
{
    void operator()(xmlParserCtxt* const context) const noexcept
    {
        xmlFreeParserCtxt(context);
    }
};
struct Schema_parser_deleter
{
    void operator()(xmlSchemaParserCtxt* const context) const noexcept
    {
        xmlSchemaFreeParserCtxt(context);
    }
};
struct Validation_deleter
{
    void operator()(xmlSchemaValidCtxt* const context) const noexcept
    {
        xmlSchemaFreeValidCtxt(context);
    }
};
struct Text_deleter
{
    void operator()(xmlChar* const text) const noexcept
    {
        xmlFree(text);
    }
};

const xmlChar* to_xml(const char* const text) noexcept
{
    return reinterpret_cast<const xmlChar*>(text); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): DEV-8
}

const char* from_xml(const xmlChar* const text) noexcept
{
    return reinterpret_cast<const char*>(text); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): DEV-8
}

std::string message_of(const xmlError* const error)
{
    std::string message{((error != nullptr) && (error->message != nullptr)) ? error->message : "unknown XML error"};
    while (!message.empty() && (message.back() == '\n'))
    {
        message.pop_back();
    }
    return message;
}

struct Error_target
{
    Configuration_report& report;
    const std::string& file;
};

// Called by libxml2 for each schema problem.
void add_schema_error(void* const user_data, const Error_pointer error)
{
    const Error_target& target{*static_cast<Error_target*>(user_data)};
    // libxml2 follows some errors with an internal warning that means nothing to a user.
    if (error->code != XML_SCHEMAV_INTERNAL)
    {
        target.report.push_back(
            {Status_code::invalid_configuration, {target.file, std::int64_t{error->line}}, message_of(error)});
    }
}

bool is_schema_include(const xmlNode& node) noexcept
{
    return (node.type == XML_ELEMENT_NODE) && (xmlStrEqual(node.name, to_xml("include")) != 0);
}

// Replaces an include element with the content of the included schema. libxml2 could follow the
// include itself, but only by opening files directly, which would bypass the File_system interface.
bool expand_include(xmlDoc& schema, xmlNode& include, const xmlDoc& included)
{
    const xmlNode* const included_root{xmlDocGetRootElement(&included)};
    for (xmlNode* child{included_root->children}; child != nullptr; child = child->next)
    {
        xmlNode* const copy{xmlDocCopyNode(child, &schema, 1)};
        if (copy == nullptr)
        {
            return false;
        }
        const xmlNode* const added{xmlAddPrevSibling(&include, copy)};
        if (added == nullptr)
        {
            xmlFreeNode(copy);
            return false;
        }
    }
    xmlUnlinkNode(&include);
    xmlFreeNode(&include);
    return true;
}

bool expand_includes(HAL::File_system& files,
                     const std::string& directory,
                     xmlDoc& schema,
                     const std::string& path,
                     Configuration_report& report)
{
    xmlNode* const root{xmlDocGetRootElement(&schema)};
    xmlNode* node{root->children};
    while (node != nullptr)
    {
        xmlNode* const next{node->next};
        if (is_schema_include(*node))
        {
            const std::string name{Element{*node, path}.text("schemaLocation")};
            std::string included_path{directory};
            included_path.append("/").append(name);
            const Document included{parse_file(files, included_path, report)};
            if (included == nullptr)
            {
                return false;
            }
            if (!expand_include(schema, *node, *included))
            {
                report.push_back({Status_code::invalid_configuration, {path, 0}, "cannot include schema " + name});
                return false;
            }
        }
        node = next;
    }
    // Without this, copied nodes would refer to namespaces of the document they came from.
    const bool is_consistent{xmlReconciliateNs(&schema, root) >= 0};
    if (!is_consistent)
    {
        report.push_back(
            {Status_code::invalid_configuration, {path, 0}, "cannot resolve the namespaces of the schema"});
    }
    return is_consistent;
}

} // namespace

void Document_deleter::operator()(xmlDoc* const document) const noexcept
{
    xmlFreeDoc(document);
}

void Schema_deleter::operator()(xmlSchema* const schema) const noexcept
{
    xmlSchemaFree(schema);
}

Document parse_file(HAL::File_system& files, const std::string& path, Configuration_report& report)
{
    // Keeps the size within the int that libxml2 takes, and limits memory use.
    constexpr std::size_t largest_file{std::size_t{16U} * 1024U * 1024U};
    const Result<std::string> content{files.read_all(path)};
    if (!content.is_ok())
    {
        report.push_back(
            {content.status().code(), {path, 0}, "cannot read file: " + std::string{to_text(content.status().code())}});
        return Document{};
    }
    if (content.value().size() > largest_file)
    {
        report.push_back({Status_code::capacity_exceeded, {path, 0}, "file is larger than 16 MiB"});
        return Document{};
    }
    const std::unique_ptr<xmlParserCtxt, Parser_deleter> parser{xmlNewParserCtxt()};
    GAF_ASSERT(parser != nullptr);
    constexpr std::int32_t options{XML_PARSE_NONET | XML_PARSE_BIG_LINES | XML_PARSE_NOERROR | XML_PARSE_NOWARNING};
    Document document{xmlCtxtReadMemory(parser.get(), content.value().data(),
                                        static_cast<std::int32_t>(content.value().size()), path.c_str(), nullptr,
                                        options)};
    if (document == nullptr)
    {
        const xmlError* const error{xmlCtxtGetLastError(parser.get())};
        const std::int64_t line{(error != nullptr) ? error->line : 0};
        report.push_back({Status_code::invalid_configuration, {path, line}, "malformed XML: " + message_of(error)});
    }
    else if (xmlGetIntSubset(document.get()) != nullptr)
    {
        report.push_back({Status_code::permission_denied, {path, 0}, "a DTD (DOCTYPE) is not allowed"});
        document.reset();
    }
    else
    {
        // The document is well formed and has no DTD.
    }
    return document;
}

std::optional<Schema> Schema::load(HAL::File_system& files,
                                   const std::string& directory,
                                   const std::string& name,
                                   Configuration_report& report)
{
    const std::string path{directory + "/" + name + ".xsd"};
    Schema schema{};
    schema.source_ = parse_file(files, path, report);
    if (schema.source_ == nullptr)
    {
        return std::nullopt;
    }
    const bool expanded{expand_includes(files, directory, *schema.source_, path, report)};
    if (!expanded)
    {
        return std::nullopt;
    }
    const std::unique_ptr<xmlSchemaParserCtxt, Schema_parser_deleter> parser{
        xmlSchemaNewDocParserCtxt(schema.source_.get())};
    GAF_ASSERT(parser != nullptr);
    Error_target target{report, path};
    xmlSchemaSetParserStructuredErrors(parser.get(), &add_schema_error, &target);
    schema.compiled_.reset(xmlSchemaParse(parser.get()));
    if (schema.compiled_ == nullptr)
    {
        report.push_back({Status_code::invalid_configuration, {path, 0}, "schema cannot be used"});
        return std::nullopt;
    }
    return schema;
}

bool Schema::validate(xmlDoc& document, const std::string& path, Configuration_report& report) const
{
    const std::unique_ptr<xmlSchemaValidCtxt, Validation_deleter> context{xmlSchemaNewValidCtxt(compiled_.get())};
    GAF_ASSERT(context != nullptr);
    const std::size_t issues_before{report.size()};
    Error_target target{report, path};
    xmlSchemaSetValidStructuredErrors(context.get(), &add_schema_error, &target);
    const bool valid{xmlSchemaValidateDoc(context.get(), &document) == 0};
    if (!valid && (report.size() == issues_before))
    {
        report.push_back({Status_code::invalid_configuration, {path, 0}, "file does not match its schema"});
    }
    return valid;
}

bool Element::is(const std::string_view name) const noexcept
{
    return (node_->type == XML_ELEMENT_NODE) && (name == from_xml(node_->name));
}

Source_location Element::where() const
{
    return Source_location{*file_, xmlGetLineNo(node_)};
}

std::optional<std::string> Element::find(const char* const name) const
{
    const std::unique_ptr<xmlChar, Text_deleter> value{xmlGetNoNsProp(node_, to_xml(name))};
    std::optional<std::string> result{};
    if (value != nullptr)
    {
        result = from_xml(value.get());
    }
    return result;
}

std::string Element::text(const char* const name) const
{
    return find(name).value_or("");
}

std::vector<Element> Element::children(const std::string_view name) const
{
    std::vector<Element> result{};
    for (const xmlNode* child{node_->children}; child != nullptr; child = child->next)
    {
        const Element element{*child, *file_};
        if (element.is(name))
        {
            result.push_back(element);
        }
    }
    return result;
}

Element root_of(const xmlDoc& document, const std::string& file)
{
    const xmlNode* const root{xmlDocGetRootElement(&document)};
    GAF_ASSERT(root != nullptr);
    return Element{*root, file};
}

} // namespace GAF::XML
