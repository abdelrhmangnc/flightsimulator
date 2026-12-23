#include <GAF/diagnostics/Event_queue.h>
#include <GAF/properties/Property_store.h>

#include <Allocation_counter.h>
#include <gtest/gtest.h>

#include <array>
#include <limits>

using namespace GAF;

namespace
{
constexpr float64 not_a_number{std::numeric_limits<float64>::quiet_NaN()};
constexpr float64 infinity{std::numeric_limits<float64>::infinity()};
constexpr Component_id writer{7U};

Time_point at(const std::int64_t ns)
{
    return Time_point::from_ns(ns);
}

Property_definition real(const std::string& path, const Access access = Access::owner_write)
{
    Property_definition definition{};
    definition.path = path;
    definition.unit = find_unit("m").value();
    definition.default_value = 1.5;
    definition.minimum = -10.0;
    definition.maximum = 10.0;
    definition.access = access;
    return definition;
}

class Property_store_test : public testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(store.define(real("/a/out")).is_ok());
        ASSERT_TRUE(store.define(real("/a/constant", Access::constant)).is_ok());
        ASSERT_TRUE(store.define(real("/a/setting", Access::external_write)).is_ok());
        ASSERT_TRUE(store.seal().is_ok());
    }
    Event_queue events{16U};
    Property_store store{events, 2U};
    const Unit m{find_unit("m").value()};
};
} // namespace

TEST(PropertyPath, Grammar)
{
    for (const char* const good : {"/a", "/simulation/time", "/sensors/imu-2/status"})
    {
        EXPECT_TRUE(is_valid_path(good)) << good;
    }
    for (const char* const bad : {"", "/", "a", "a/b", "/a/", "//a", "/a//b", "/A", "/a_b", "/1a", "/a b", "/-a"})
    {
        EXPECT_FALSE(is_valid_path(bad)) << bad;
    }
}

TEST(PropertyValue, ParsesOnlyCompleteFiniteValues)
{
    EXPECT_EQ(std::get<std::int32_t>(parse_value(Property_type::int32, "-5").value()), -5);
    EXPECT_DOUBLE_EQ(std::get<float64>(parse_value(Property_type::real64, "2.5e3").value()), 2500.0);
    EXPECT_TRUE(std::get<bool>(parse_value(Property_type::boolean, "true").value()));
    EXPECT_EQ(view(std::get<Text>(parse_value(Property_type::text, "hello").value())), "hello");

    EXPECT_EQ(parse_value(Property_type::int32, "2147483648").status().code(), Status_code::out_of_range);
    EXPECT_EQ(parse_value(Property_type::uint32, "-1").status().code(), Status_code::invalid_argument);
    EXPECT_EQ(parse_value(Property_type::int32, "1.5").status().code(), Status_code::invalid_argument);
    EXPECT_EQ(parse_value(Property_type::real64, "1.5x").status().code(), Status_code::invalid_argument);
    EXPECT_EQ(parse_value(Property_type::real64, "").status().code(), Status_code::invalid_argument);
    EXPECT_EQ(parse_value(Property_type::real64, "nan").status().code(), Status_code::not_finite);
    EXPECT_EQ(parse_value(Property_type::real64, "inf").status().code(), Status_code::not_finite);
    EXPECT_EQ(parse_value(Property_type::boolean, "1").status().code(), Status_code::invalid_argument);
}

TEST(PropertyValue, VectorsAndAttitudesNeedEveryNumber)
{
    const auto code = [](const Property_type type, const std::string_view text)
    {
        return parse_value(type, text).status().code();
    };
    EXPECT_EQ(parse_value(Property_type::vector3, "1 -2.5  3e1").value(),
              Property_value(Vector3_value{1.0, -2.5, 30.0}));
    EXPECT_EQ(parse_value(Property_type::attitude, "0.6 0 0.8 0").value(),
              Property_value(Attitude_value{0.6, 0.0, 0.8, 0.0}));
    for (const char* const bad :
         {"", " ", "1", "1 2", "1 2 ", "1 2 3 4", "1 2 3 ", " 1 2 3", "1,2,3", "1 2 x", "1-2 3"})
    {
        EXPECT_EQ(code(Property_type::vector3, bad), Status_code::invalid_argument) << bad;
    }
    EXPECT_EQ(code(Property_type::vector3, "1 nan 3"), Status_code::not_finite);
    EXPECT_EQ(code(Property_type::vector3, "1 2 1e999"), Status_code::out_of_range);
    EXPECT_EQ(code(Property_type::attitude, "1 0 0"), Status_code::invalid_argument);
    EXPECT_EQ(code(Property_type::attitude, "1 0 0 inf"), Status_code::not_finite);
    EXPECT_EQ(code(Property_type::attitude, "0 0 0 0"), Status_code::out_of_range);
    EXPECT_EQ(code(Property_type::attitude, "1 0 0 0.01"), Status_code::out_of_range);
}

TEST(PropertyValue, EveryElementIsChecked)
{
    for (std::size_t bad{0U}; bad < 3U; ++bad)
    {
        std::array<float64, 3> xyz{};
        xyz.at(bad) = 2.0;
        const auto check = [&xyz]
        {
            return check_value(Vector3_value{xyz[0], xyz[1], xyz[2]}, -1.0, 1.0).code();
        };
        EXPECT_EQ(check(), Status_code::out_of_range);
        xyz.at(bad) = -2.0;
        EXPECT_EQ(check(), Status_code::out_of_range);
        xyz.at(bad) = not_a_number;
        EXPECT_EQ(check(), Status_code::not_finite);
        xyz.at(bad) = 1.0;
        EXPECT_EQ(check(), Status_code::ok);
    }
    EXPECT_EQ(check_value(Attitude_value{0.0, 0.0, 0.0, -1.0}, {}, {}).code(), Status_code::ok);
    EXPECT_EQ(check_value(Attitude_value{1.0, not_a_number, 0.0, 0.0}, {}, {}).code(), Status_code::not_finite);
    EXPECT_EQ(check_value(Attitude_value{1.0e200, 0.0, 0.0, 0.0}, {}, {}).code(), Status_code::out_of_range);
    // Rounding errors are accepted, drift is not.
    EXPECT_EQ(check_value(Attitude_value{1.0 + 1.0e-9, 0.0, 0.0, 0.0}, {}, {}).code(), Status_code::ok);
    EXPECT_EQ(check_value(Attitude_value{1.0 + 1.0e-5, 0.0, 0.0, 0.0}, {}, {}).code(), Status_code::out_of_range);
}

TEST(PropertyDefinition, OnlyVectorsHaveAFrame)
{
    for (const char* const good : {"", "ned", "body", "camera-2"})
    {
        EXPECT_TRUE(check_frame(Property_type::vector3, good).is_ok()) << good;
    }
    for (const char* const bad : {"NED", "2d", "-a", "a b", "a/b"})
    {
        EXPECT_EQ(check_frame(Property_type::vector3, bad).code(), Status_code::frame_mismatch) << bad;
    }
    EXPECT_TRUE(check_frame(Property_type::attitude, "").is_ok());
    EXPECT_EQ(check_frame(Property_type::attitude, "ned").code(), Status_code::frame_mismatch);
    Property_definition definition{real("/a")};
    definition.frame = "ned";
    EXPECT_EQ(check_definition(definition).code(), Status_code::frame_mismatch);
}

TEST(PropertyValue, TextKeepsItsTerminator)
{
    EXPECT_TRUE(make_text(std::string(63U, 'x')).is_ok());
    EXPECT_EQ(make_text(std::string(64U, 'x')).status().code(), Status_code::out_of_range);
}

TEST(PropertyDefinition, RejectsInconsistentDefinitions)
{
    Property_definition definition{real("/a")};
    EXPECT_TRUE(check_definition(definition).is_ok());

    definition = real("a");
    EXPECT_EQ(check_definition(definition).code(), Status_code::invalid_argument);
    definition = real("/a");
    definition.default_value = std::int32_t{1};
    EXPECT_EQ(check_definition(definition).code(), Status_code::type_mismatch);
    definition = real("/a");
    definition.unit = find_unit("km").value();
    EXPECT_EQ(check_definition(definition).code(), Status_code::unit_mismatch);
    definition = real("/a");
    definition.default_value = 11.0;
    EXPECT_EQ(check_definition(definition).code(), Status_code::out_of_range);
    definition = real("/a");
    definition.minimum = 20.0;
    EXPECT_EQ(check_definition(definition).code(), Status_code::invalid_argument);
    definition = real("/a");
    definition.maximum = infinity;
    EXPECT_EQ(check_definition(definition).code(), Status_code::not_finite);
    definition = real("/a");
    definition.type = Property_type::boolean;
    definition.default_value = true;
    EXPECT_EQ(check_definition(definition).code(), Status_code::invalid_argument); // bounds on a bool
    definition.type = Property_type::attitude;
    definition.default_value = Attitude_value{};
    EXPECT_EQ(check_definition(definition).code(), Status_code::invalid_argument); // bounds on an attitude
    definition.type = Property_type::vector3;
    definition.default_value = Vector3_value{0.0, 0.0, 11.0};
    EXPECT_EQ(check_definition(definition).code(), Status_code::out_of_range);
    definition.default_value = Vector3_value{0.0, 0.0, 10.0};
    EXPECT_TRUE(check_definition(definition).is_ok());
}

TEST(PropertyDefinition, RejectsIntegerBoundsThatFloat64CannotHoldExactly)
{
    Property_definition definition{};
    definition.path = "/a";
    definition.type = Property_type::int64;
    definition.default_value = std::int64_t{0};
    definition.maximum = 9007199254740991.0;
    EXPECT_TRUE(check_definition(definition).is_ok());
    EXPECT_EQ(check_value(std::int64_t{9007199254740993}, {}, definition.maximum).code(), Status_code::out_of_range);
    definition.maximum = 9007199254740992.0;
    EXPECT_EQ(check_definition(definition).code(), Status_code::invalid_argument);
}

TEST_F(Property_store_test, DefinesOnceAndOnlyBeforeSealing)
{
    EXPECT_EQ(store.define(real("/late")).code(), Status_code::invalid_state);
    EXPECT_EQ(store.seal().code(), Status_code::invalid_state);
    Property_store fresh{events, 1U};
    EXPECT_TRUE(fresh.define(real("/a")).is_ok());
    EXPECT_EQ(fresh.define(real("/a")).code(), Status_code::already_exists);
    EXPECT_EQ(fresh.size(), 1U);
    EXPECT_EQ(fresh.resolve_input<float64>("/a", {m, {}, false}).status().code(), Status_code::invalid_state);
}

TEST_F(Property_store_test, ResolutionChecksPathTypeAndUnit)
{
    EXPECT_EQ(store.resolve_input<float64>("/a/none", {m, {}, false}).status().code(), Status_code::not_found);
    EXPECT_EQ(store.resolve_input<std::int32_t>("/a/out", {m, {}, false}).status().code(), Status_code::type_mismatch);
    EXPECT_EQ(store.resolve_input<float64>("/a/out", {find_unit("s").value(), {}, false}).status().code(),
              Status_code::unit_mismatch);
    // Same dimension but not SI: nothing converts at run time, so this must fail too.
    EXPECT_EQ(store.resolve_input<float64>("/a/out", {find_unit("km").value(), {}, false}).status().code(),
              Status_code::unit_mismatch);
}

TEST_F(Property_store_test, EachPropertyHasOneWriter)
{
    EXPECT_TRUE(store.claim_output<float64>("/a/out", m, writer).is_ok());
    EXPECT_EQ(store.claim_output<float64>("/a/out", m, Component_id{8U}).status().code(), Status_code::already_exists);
    EXPECT_EQ(store.owner(store.find("/a/out").value()), writer);
    EXPECT_EQ(store.claim_output<float64>("/a/constant", m, writer).status().code(), Status_code::permission_denied);
    EXPECT_EQ(store.claim_output<float64>("/a/setting", m, writer).status().code(), Status_code::permission_denied);
}

TEST_F(Property_store_test, WriteIsVisibleImmediatelyWithItsTimestamp)
{
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto input = store.resolve_input<float64>("/a/out", {m, {}, false}).value();
    EXPECT_EQ(input.read(at(0)).quality, Quality::never_written);
    EXPECT_DOUBLE_EQ(input.read(at(0)).value, 1.5);
    EXPECT_TRUE(output.write(3.0, at(40)).is_ok());
    const Sample<float64> sample{input.read(at(50))};
    EXPECT_DOUBLE_EQ(sample.value, 3.0);
    EXPECT_EQ(sample.time.ns(), 40);
    EXPECT_EQ(sample.quality, Quality::valid);
}

TEST_F(Property_store_test, BadWritesKeepTheLastGoodValueAndAreReported)
{
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto input = store.resolve_input<float64>("/a/out", {m, {}, false}).value();
    ASSERT_TRUE(output.write(3.0, at(10)).is_ok());
    EXPECT_EQ(output.write(not_a_number, at(20)).code(), Status_code::not_finite);
    EXPECT_EQ(output.write(-infinity, at(21)).code(), Status_code::not_finite);
    EXPECT_EQ(output.write(10.5, at(22)).code(), Status_code::out_of_range);

    const Sample<float64> sample{input.read(at(30))};
    EXPECT_DOUBLE_EQ(sample.value, 3.0);
    EXPECT_EQ(sample.time.ns(), 10);
    EXPECT_EQ(sample.quality, Quality::invalid);
    EXPECT_EQ(events.count(Event_code::write_rejected), 3);
    const Event event{*events.pop()};
    EXPECT_EQ(event.source, writer);
    EXPECT_EQ(event.property, store.find("/a/out").value());
    EXPECT_EQ(event.detail, static_cast<std::int64_t>(Status_code::not_finite));

    EXPECT_TRUE(output.write(10.0, at(40)).is_ok()); // the bound itself is allowed
    EXPECT_EQ(input.read(at(40)).quality, Quality::valid);
}

TEST_F(Property_store_test, StalenessDependsOnTheReader)
{
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto strict = store.resolve_input<float64>("/a/out", {m, Duration::from_ns(10), false}).value();
    const auto relaxed = store.resolve_input<float64>("/a/out", {m, {}, false}).value();
    ASSERT_TRUE(output.write(3.0, at(100)).is_ok());
    EXPECT_EQ(strict.read(at(110)).quality, Quality::valid);
    EXPECT_EQ(strict.read(at(111)).quality, Quality::stale);
    EXPECT_EQ(relaxed.read(at(111)).quality, Quality::valid);
    output.invalidate();
    EXPECT_EQ(strict.read(at(111)).quality, Quality::invalid); // invalid outranks stale
    EXPECT_EQ(store.resolve_input<float64>("/a/out", {m, Duration::from_ns(-1), false}).status().code(),
              Status_code::invalid_argument);
}

TEST_F(Property_store_test, ValuesFromTheFutureAreNotTrusted)
{
    // Otherwise a source with a wrong clock could fail without its data ever becoming stale.
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto strict = store.resolve_input<float64>("/a/out", {m, Duration::from_ns(10), false}).value();
    const auto relaxed = store.resolve_input<float64>("/a/out", {m, {}, false}).value();
    ASSERT_TRUE(output.write(3.0, at(100)).is_ok());
    EXPECT_EQ(strict.read(at(99)).quality, Quality::invalid);
    EXPECT_EQ(relaxed.read(at(99)).quality, Quality::invalid);
    EXPECT_EQ(strict.read(at(100)).quality, Quality::valid);
}

TEST_F(Property_store_test, ConstantsNeverGoStale)
{
    const auto input = store.resolve_input<float64>("/a/constant", {m, Duration::from_ns(1), false}).value();
    EXPECT_EQ(input.read(at(1'000'000)).quality, Quality::valid);
}

TEST_F(Property_store_test, DelayedInputSeesTheStartOfTheTick)
{
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto delayed = store.resolve_input<float64>("/a/out", {m, {}, true}).value();
    ASSERT_TRUE(output.write(1.0, at(0)).is_ok());
    store.begin_tick(at(10));
    ASSERT_TRUE(output.write(2.0, at(10)).is_ok());
    EXPECT_DOUBLE_EQ(delayed.read(at(10)).value, 1.0);
    store.begin_tick(at(20));
    EXPECT_DOUBLE_EQ(delayed.read(at(20)).value, 2.0);
    EXPECT_EQ(delayed.read(at(20)).time.ns(), 10);
}

TEST_F(Property_store_test, ExternalWritesApplyAtTheStartOfATick)
{
    const Property_id setting{store.find("/a/setting").value()};
    const auto input = store.resolve_input<float64>("/a/setting", {m, {}, true}).value();
    EXPECT_TRUE(store.request_external_write(setting, 4.0, at(5)).is_ok());
    EXPECT_TRUE(store.request_external_write(setting, 5.0, at(6)).is_ok());
    EXPECT_EQ(store.request_external_write(setting, 6.0, at(7)).code(), Status_code::capacity_exceeded);
    EXPECT_DOUBLE_EQ(std::get<float64>(store.sample(setting).value().value), 1.5);
    store.begin_tick(at(10));
    EXPECT_DOUBLE_EQ(input.read(at(10)).value, 5.0); // last request wins, and delayed readers see it
    EXPECT_EQ(input.read(at(10)).time.ns(), 10);
}

TEST_F(Property_store_test, BadExternalWritesAreRefusedAndReported)
{
    const Property_id setting{store.find("/a/setting").value()};
    const Property_id output{store.find("/a/out").value()};
    EXPECT_EQ(store.request_external_write(output, 1.0, at(0)).code(), Status_code::permission_denied);
    EXPECT_EQ(store.request_external_write(setting, true, at(0)).code(), Status_code::type_mismatch);
    EXPECT_EQ(store.request_external_write(setting, 99.0, at(0)).code(), Status_code::out_of_range);
    EXPECT_EQ(store.request_external_write(setting, not_a_number, at(0)).code(), Status_code::not_finite);
    EXPECT_EQ(store.request_external_write(Property_id{99U}, 1.0, at(0)).code(), Status_code::not_found);
    EXPECT_EQ(events.count(Event_code::external_write_rejected), 5);
    store.begin_tick(at(1));
    EXPECT_EQ(store.sample(setting).value().quality, Quality::valid);
    EXPECT_DOUBLE_EQ(std::get<float64>(store.sample(setting).value().value), 1.5);
}

TEST_F(Property_store_test, UnconnectedPortsAreSafe)
{
    Output_port<float64> output{};
    EXPECT_EQ(output.write(1.0, at(0)).code(), Status_code::invalid_state);
    output.invalidate();
    EXPECT_EQ(Input_port<float64>{}.read(at(0)).quality, Quality::invalid);
}

TEST(PropertyStore, SupportsEveryType)
{
    Event_queue events{4U};
    Property_store store{events, 1U};
    const Property_value values[]{true,
                                  std::int32_t{-1},
                                  std::uint32_t{1U},
                                  std::int64_t{2},
                                  0.5,
                                  make_text("on").value(),
                                  Vector3_value{1.0, 2.0, 3.0},
                                  Attitude_value{0.6, 0.0, 0.8, 0.0}};
    for (const Property_value& value : values)
    {
        Property_definition definition{};
        definition.type = type_of(value);
        definition.path = "/" + std::string{to_text(definition.type)};
        definition.default_value = value;
        ASSERT_TRUE(store.define(definition).is_ok());
    }
    ASSERT_TRUE(store.seal().is_ok());
    for (const Property_value& value : values)
    {
        const Property_id id{store.find("/" + std::string{to_text(type_of(value))}).value()};
        EXPECT_EQ(store.sample(id).value().value, value);
    }
    auto vector = store.claim_output<Vector3_value>("/vector3", Unit{}, writer).value();
    const auto reader = store.resolve_input<Vector3_value>("/vector3", {{}, {}, true}).value();
    store.begin_tick(at(1));
    EXPECT_TRUE(vector.write({4.0, 5.0, 6.0}, at(1)).is_ok());
    EXPECT_EQ(vector.write({4.0, not_a_number, 6.0}, at(1)).code(), Status_code::not_finite);
    EXPECT_EQ(store.sample(store.find("/vector3").value()).value().quality, Quality::invalid);
    EXPECT_TRUE(vector.write({4.0, 5.0, 6.0}, at(1)).is_ok());
    EXPECT_EQ(reader.read(at(1)).quality, Quality::never_written); // still sees the start of the tick
    store.begin_tick(at(2));
    EXPECT_EQ(reader.read(at(2)).value, (Vector3_value{4.0, 5.0, 6.0}));
    store.invalidate_outputs(writer);
    EXPECT_EQ(store.sample(store.find("/vector3").value()).value().quality, Quality::invalid);
    store.reset_values();
    EXPECT_EQ(store.sample(store.find("/vector3").value()).value().value, values[6U]);
    EXPECT_EQ(store.claim_output<Attitude_value>("/vector3", Unit{}, writer).status().code(),
              Status_code::type_mismatch);
    auto text = store.claim_output<Text>("/text", Unit{}, writer).value();
    EXPECT_TRUE(text.write(make_text("off").value(), at(1)).is_ok());
    EXPECT_EQ(view(store.resolve_input<Text>("/text", {}).value().read(at(1)).value), "off");
}

TEST_F(Property_store_test, RunTimeOperationsDoNotAllocate)
{
    auto output = store.claim_output<float64>("/a/out", m, writer).value();
    const auto input = store.resolve_input<float64>("/a/out", {m, Duration::from_ns(5), true}).value();
    const Property_id setting{store.find("/a/setting").value()};
    const std::int64_t before{Testing::allocation_count()};
    float64 sum{0.0};
    for (std::int64_t tick{0}; tick < 100; ++tick)
    {
        store.begin_tick(at(tick));
        static_cast<void>(output.write((tick % 2 == 0) ? 1.0 : not_a_number, at(tick)));
        static_cast<void>(store.request_external_write(setting, 2.0, at(tick)));
        sum += input.read(at(tick)).value;
    }
    EXPECT_EQ(Testing::allocation_count(), before);
    EXPECT_GT(sum, 0.0);
}
