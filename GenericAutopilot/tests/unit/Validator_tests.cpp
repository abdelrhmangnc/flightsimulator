#include <GAF/configuration/Configuration_validator.h>

#include <Test_descriptors.h>
#include <gtest/gtest.h>

using namespace GAF;

namespace
{

// Components that only take part in ordering. Each output "x" is property "/x".
Component_description
node(const std::string& id, const std::vector<std::string>& reads, const std::vector<std::string>& after = {})
{
    Component_description component{};
    component.id = id;
    component.outputs.push_back({"out", "/" + id, {}, false, {}});
    for (const std::string& name : reads)
    {
        const bool delayed{name.front() == '~'};
        component.inputs.push_back({"in", "/" + (delayed ? name.substr(1U) : name), {}, delayed, {}});
    }
    for (const std::string& name : after)
    {
        component.order.push_back({name, {}});
    }
    return component;
}

std::string order_of(const std::vector<Component_description>& components)
{
    System_description system{};
    system.components = components;
    Configuration_report report{};
    const Result<Execution_order> order{order_components(system, report)};
    std::string text{};
    if (order.is_ok())
    {
        for (const std::size_t index : order.value().sequence)
        {
            text += system.components[index].id;
        }
    }
    else
    {
        text = report.at(0U).message;
    }
    return text;
}

} // namespace

TEST(ExecutionOrder, UnrelatedComponentsKeepDeclarationOrder)
{
    EXPECT_EQ(order_of({node("c", {}), node("a", {}), node("b", {})}), "cab");
    EXPECT_EQ(order_of({}), "");
}

TEST(ExecutionOrder, ProducersRunBeforeConsumers)
{
    EXPECT_EQ(order_of({node("a", {"b"}), node("b", {"c"}), node("c", {})}), "cba");
    EXPECT_EQ(order_of({node("a", {}), node("d", {"b", "c"}), node("b", {"a"}), node("c", {"a"})}), "abcd");
}

TEST(ExecutionOrder, ExplicitConstraintsApply)
{
    EXPECT_EQ(order_of({node("a", {}, {"b"}), node("b", {})}), "ba");
}

TEST(ExecutionOrder, CycleIsNamedInDataFlowOrder)
{
    // "z" depends on the cycle but is not part of it, so it must not be named.
    const std::string message{
        order_of({node("z", {"a"}), node("a", {"c"}), node("b", {"a"}), node("c", {"b"}), node("ok", {})})};
    EXPECT_NE(message.find("'b' -> 'c' -> 'a' -> 'b'"), std::string::npos) << message;
    EXPECT_EQ(message.find("'z'"), std::string::npos) << message;
}

TEST(ExecutionOrder, DelayedInputBreaksACycle)
{
    EXPECT_EQ(order_of({node("a", {"~b"}), node("b", {"a"})}), "ab");
    EXPECT_NE(order_of({node("a", {"a"})}).find("'a' -> 'a'"), std::string::npos);
    EXPECT_EQ(order_of({node("a", {"~a"})}), "a");
}

TEST(ResolveParameters, ConvertsUnitsAndFillsDefaults)
{
    Component_description component{};
    component.parameters = {{"time-constant", "250", "ms", {}}, {"limit", "90", "deg", {}}};
    Configuration_report report{};
    const Result<Parameter_set> set{resolve_parameters(component, Testing::filter_type, report)};
    ASSERT_TRUE(set.is_ok());
    EXPECT_DOUBLE_EQ(set.value().get<float64>("time-constant").value(), 0.25);
    EXPECT_DOUBLE_EQ(set.value().get<float64>("limit").value(), 1.57079632679489661923);
    EXPECT_EQ(set.value().get<std::int32_t>("order").value(), 1);
    EXPECT_EQ(set.value().get<float64>("order").status().code(), Status_code::type_mismatch);
    EXPECT_EQ(set.value().get<float64>("none").status().code(), Status_code::not_found);
}

TEST(ResolveParameters, VectorsAreScaledAndAttitudesAreNot)
{
    const Parameter_descriptor parameters[]{
        {"rate", Property_type::vector3, find_unit("rad/s").value(), {}, -7.0, 7.0},
        {"attitude", Property_type::attitude, Unit{}, Property_value{Attitude_value{}}, {}, {}}};
    const Component_descriptor type{"test.spatial", Span<const Parameter_descriptor>{parameters}, {}, {}};
    Component_description component{};
    component.parameters = {{"rate", "180 0 -360", "deg/s", {}}};
    Configuration_report report{};
    const Result<Parameter_set> set{resolve_parameters(component, type, report)};
    ASSERT_TRUE(set.is_ok());
    const Vector3_value rate{set.value().get<Vector3_value>("rate").value()};
    EXPECT_DOUBLE_EQ(rate.x, 3.14159265358979323846);
    EXPECT_DOUBLE_EQ(rate.y, 0.0);
    EXPECT_DOUBLE_EQ(rate.z, -6.28318530717958647692);
    EXPECT_EQ(set.value().get<Attitude_value>("attitude").value(), Attitude_value{});

    component.parameters = {{"rate", "0 0 500", "deg/s", {}}, {"attitude", "1 1 0 0", "1", {}}};
    EXPECT_FALSE(resolve_parameters(component, type, report).is_ok());
    ASSERT_EQ(report.size(), 2U);
    EXPECT_EQ(report[0].code, Status_code::out_of_range); // the limit is in rad/s
    EXPECT_NE(report[1].message.find("not a unit quaternion"), std::string::npos) << report[1].message;
    component.parameters = {{"rate", "0 0 0", "deg/s", {}}, {"attitude", "1 0 0 0", "%", {}}};
    report.clear();
    EXPECT_FALSE(resolve_parameters(component, type, report).is_ok());
}

TEST(ResolveParameters, IntegersAreNeverScaled)
{
    Component_description component{};
    component.parameters = {{"time-constant", "1", "s", {}}, {"order", "200", "%", {}}};
    Configuration_report report{};
    EXPECT_FALSE(resolve_parameters(component, Testing::filter_type, report).is_ok());
    ASSERT_EQ(report.size(), 1U);
    EXPECT_EQ(report[0].code, Status_code::unit_mismatch);
}

TEST(Validate, FramesOfConnectedVectorsMustAgree)
{
    const Port_descriptor outputs[]{{"out", Property_type::vector3, {}, true, "ned"}};
    const Port_descriptor inputs[]{{"in", Property_type::vector3, {}, false, "ned"},
                                   {"any", Property_type::vector3, {}, false}};
    Component_catalog catalog{};
    ASSERT_TRUE(catalog.add({"writer", {}, {}, Span<const Port_descriptor>{outputs}}).is_ok());
    ASSERT_TRUE(catalog.add({"reader", {}, Span<const Port_descriptor>{inputs}, {}}).is_ok());
    // Problems found when one property with this frame connects the writer to one input of the reader.
    const auto problems = [&catalog](const std::string& frame, const std::string& input)
    {
        System_description system{};
        Property_declaration vector{};
        vector.definition.path = "/vector";
        vector.definition.type = Property_type::vector3;
        vector.definition.default_value = Vector3_value{};
        vector.definition.frame = frame;
        system.properties = {vector};
        Component_description writer{};
        writer.id = "writer";
        writer.type = "writer";
        writer.rate_hz = system.base_rate_hz;
        writer.outputs = {{"out", "/vector", {}, false, {}}};
        Component_description reader{};
        reader.id = "reader";
        reader.type = "reader";
        reader.rate_hz = system.base_rate_hz;
        reader.inputs = {{input, "/vector", {}, false, {}}};
        system.components = {writer, reader};
        Configuration_report report{};
        const bool is_valid{validate(system, catalog, report).is_ok()};
        EXPECT_EQ(is_valid, report.empty());
        for (const Configuration_issue& issue : report)
        {
            EXPECT_EQ(issue.code, Status_code::frame_mismatch) << issue.message;
        }
        return report.size();
    };
    EXPECT_EQ(problems("ned", "in"), 0U);
    EXPECT_EQ(problems("ned", "any"), 0U);
    EXPECT_EQ(problems("body", "in"), 2U); // the writer and the reader both disagree
    EXPECT_EQ(problems("body", "any"), 1U);
    EXPECT_EQ(problems("", "in"), 2U); // not stated
}
