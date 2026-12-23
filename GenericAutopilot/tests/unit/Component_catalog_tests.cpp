#include <Test_descriptors.h>
#include <gtest/gtest.h>

using namespace GAF;

TEST(ComponentCatalog, FindsWhatWasAdded)
{
    const Component_catalog catalog{Testing::make_catalog()};
    ASSERT_NE(catalog.find("test.filter"), nullptr);
    EXPECT_EQ(catalog.find("test.filter")->inputs.size(), 2U);
    EXPECT_EQ(catalog.find("test.none"), nullptr);
}

TEST(ComponentCatalog, ListsTypesInOrder)
{
    EXPECT_EQ(Testing::make_catalog().type_names(), (std::vector<std::string>{"test.filter", "test.source"}));
}

TEST(ComponentCatalog, RejectsInconsistentContracts)
{
    Component_catalog catalog{Testing::make_catalog()};
    EXPECT_EQ(catalog.add(Testing::source_type).code(), Status_code::already_exists);
    EXPECT_EQ(catalog.add({"", {}, {}, {}}).code(), Status_code::invalid_argument);

    const Port_descriptor repeated[]{{"a"}, {"a"}};
    EXPECT_EQ(catalog.add({"x", {}, Span<const Port_descriptor>{repeated}, {}}).code(), Status_code::already_exists);
    const Port_descriptor not_si[]{{"a", Property_type::real64, find_unit("deg").value(), true}};
    EXPECT_EQ(catalog.add({"x", {}, {}, Span<const Port_descriptor>{not_si}}).code(), Status_code::unit_mismatch);
    for (const Port_descriptor& bad_frame : {Port_descriptor{"a", Property_type::real64, {}, true, "ned"},
                                             Port_descriptor{"a", Property_type::attitude, {}, true, "ned"},
                                             Port_descriptor{"a", Property_type::vector3, {}, true, "North East"}})
    {
        EXPECT_EQ(catalog.add({"x", {}, Span<const Port_descriptor>{&bad_frame, 1U}, {}}).code(),
                  Status_code::frame_mismatch);
    }
    const Parameter_descriptor bad_default[]{{"p", Property_type::real64, {}, Property_value{2.0}, 0.0, 1.0}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{bad_default}, {}, {}}).code(),
              Status_code::out_of_range);
    const Port_descriptor unnamed_port[]{{""}};
    EXPECT_EQ(catalog.add({"x", {}, Span<const Port_descriptor>{unnamed_port}, {}}).code(),
              Status_code::invalid_argument);
    const Parameter_descriptor unnamed[]{{"", Property_type::real64, {}, {}, {}, {}}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{unnamed}, {}, {}}).code(),
              Status_code::invalid_argument);
    const Parameter_descriptor degrees[]{{"p", Property_type::real64, find_unit("deg").value(), {}, {}, {}}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{degrees}, {}, {}}).code(), Status_code::unit_mismatch);
    const Parameter_descriptor bad_type[]{{"p", Property_type::real64, {}, Property_value{true}, {}, {}}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{bad_type}, {}, {}}).code(),
              Status_code::type_mismatch);
}
