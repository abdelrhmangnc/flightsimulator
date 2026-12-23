// Tests of the tutorial components. docs/developer-guide.md refers to them.
#include <Cart.h>
#include <Position_switch.h>

#include <GAF/runtime/System.h>

#include <Fakes.h>
#include <gtest/gtest.h>

using namespace GAF;

namespace
{

class Position_switch_test : public testing::Test
{
protected:
    // The property can be set from outside, so the test can play the part of the vehicle.
    void SetUp() override
    {
        Property_declaration position{};
        position.definition.path = "/position";
        position.definition.unit = find_unit("m").value();
        position.definition.access = Access::external_write;
        Property_declaration is_on{};
        is_on.definition.path = "/is-on";
        is_on.definition.type = Property_type::boolean;
        is_on.definition.default_value = false;
        description.properties = {position, is_on};

        Component_description component{};
        component.id = "switch";
        component.type = "tutorial.position-switch";
        component.rate_hz = 100;
        component.parameters = {{"on-above", "2", "m", {}}, {"margin", "0.5", "m", {}}};
        component.inputs = {{"position", "/position", Duration::from_ns(20'000'000), false, {}}};
        component.outputs = {{"is-on", "/is-on", {}, false, {}}};
        description.components = {component};
        description.base_rate_hz = 100;

        ASSERT_TRUE(Tutorial::register_position_switch(registry).is_ok());
        ASSERT_TRUE(system.configure(description, registry, report).is_ok());
        ASSERT_TRUE(system.initialize().is_ok());
        ASSERT_TRUE(system.start().is_ok());
    }
    // Runs one tick with the cart at this position.
    bool is_on_at(const float64 position_m)
    {
        Property_store& store{*system.properties()};
        const Property_id position{store.find("/position").value()};
        EXPECT_TRUE(store.request_external_write(position, position_m, Time_point{}).is_ok());
        EXPECT_TRUE(system.step().is_ok());
        return std::get<bool>(output().value);
    }
    Sample<Property_value> output()
    {
        const Property_store& store{*system.properties()};
        return store.sample(store.find("/is-on").value()).value();
    }

    System_description description{};
    Component_registry registry{};
    Configuration_report report{};
    Testing::Fake_time time{};
    Testing::Fake_stopwatch stopwatch{};
    System system{Services{time, stopwatch}};
};

} // namespace

TEST_F(Position_switch_test, SwitchesWithAMargin)
{
    EXPECT_FALSE(is_on_at(1.9));
    EXPECT_TRUE(is_on_at(2.1));
    EXPECT_TRUE(is_on_at(1.6)); // below the limit, but within the margin
    EXPECT_FALSE(is_on_at(1.4));
    EXPECT_FALSE(is_on_at(1.6));
}

TEST_F(Position_switch_test, DoesNotHideOldInput)
{
    EXPECT_TRUE(is_on_at(2.1));
    ASSERT_TRUE(system.run(5).is_ok()); // no new position for 50 ms
    EXPECT_EQ(output().quality, Quality::invalid);
}
