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

TEST(ComponentCatalog, RejectsInconsistentContracts)
{
    Component_catalog catalog{Testing::make_catalog()};
    EXPECT_EQ(catalog.add(Testing::source_type).code(), Status_code::already_exists);
    EXPECT_EQ(catalog.add({"", {}, {}, {}}).code(), Status_code::invalid_argument);

    const Port_descriptor repeated[]{{"a"}, {"a"}};
    EXPECT_EQ(catalog.add({"x", {}, Span<const Port_descriptor>{repeated}, {}}).code(), Status_code::already_exists);
    const Port_descriptor not_si[]{{"a", Property_type::real64, find_unit("deg").value(), true}};
    EXPECT_EQ(catalog.add({"x", {}, {}, Span<const Port_descriptor>{not_si}}).code(), Status_code::unit_mismatch);
    const Parameter_descriptor bad_default[]{{"p", Property_type::real64, {}, Property_value{2.0}, 0.0, 1.0}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{bad_default}, {}, {}}).code(),
              Status_code::out_of_range);
    const Parameter_descriptor bad_type[]{{"p", Property_type::real64, {}, Property_value{true}, {}, {}}};
    EXPECT_EQ(catalog.add({"x", Span<const Parameter_descriptor>{bad_type}, {}, {}}).code(),
              Status_code::type_mismatch);
}
