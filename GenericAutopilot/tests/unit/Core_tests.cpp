#include <GAF/core/Identifier.h>
#include <GAF/core/Result.h>
#include <GAF/core/Span.h>
#include <GAF/core/Time.h>
#include <GAF/core/Unit.h>
#include <GAF/core/Unit_constants.h>

#include <gtest/gtest.h>

#include <limits>
#include <set>
#include <type_traits>

using namespace GAF;

TEST(Status, DefaultsToOk)
{
    EXPECT_TRUE(Status{}.is_ok());
    EXPECT_FALSE(Status{Status_code::io_error}.is_ok());
}

TEST(Status, EveryCodeHasDistinctText)
{
    std::set<std::string_view> texts{};
    const auto last = static_cast<int>(Status_code::component_fault);
    for (int i{0}; i <= last; ++i)
    {
        texts.insert(to_text(static_cast<Status_code>(i)));
    }
    EXPECT_EQ(texts.size(), static_cast<std::size_t>(last) + 1U);
    EXPECT_EQ(texts.count("unknown"), 0U);
}

TEST(Result, HoldsValueOrError)
{
    const Result<int> good{7};
    EXPECT_TRUE(good.is_ok());
    EXPECT_TRUE(good.status().is_ok());
    EXPECT_EQ(good.value(), 7);
    const Result<int> bad{Status_code::not_found};
    EXPECT_FALSE(bad.is_ok());
    EXPECT_EQ(bad.status().code(), Status_code::not_found);
}

TEST(ResultDeathTest, MisuseTerminatesWithLocation)
{
    if (!assertions_enabled())
    {
        GTEST_SKIP() << "assertions are disabled in this build";
    }
    const Result<int> bad{Status_code::not_found};
    EXPECT_DEATH(static_cast<void>(bad.value()), "Result.h:.*assertion failed");
    EXPECT_DEATH(static_cast<void>(Result<int>{Status_code::ok}), "assertion failed");
}

TEST(Span, ViewsElements)
{
    int data[]{1, 2, 3};
    const Span<int> span{data};
    int sum{0};
    for (const int value : span)
    {
        sum += value;
    }
    EXPECT_EQ(sum, 6);
    EXPECT_EQ(span.size(), 3U);
    span[1U] = 9;
    EXPECT_EQ(data[1], 9);
    EXPECT_EQ(Span<int>{}.size(), 0U);
}

TEST(SpanDeathTest, OutOfBoundsTerminates)
{
    if (!assertions_enabled())
    {
        GTEST_SKIP() << "assertions are disabled in this build";
    }
    int data[]{1};
    const Span<int> span{data};
    EXPECT_DEATH(static_cast<void>(span[1U]), "assertion failed");
}

TEST(Time, TickTimeIsExactForRatesThatDoNotDivideASecond)
{
    EXPECT_EQ(tick_time(0, 600).ns(), 0);
    EXPECT_EQ(tick_time(1, 600).ns(), 1'666'666);
    EXPECT_EQ(tick_time(600, 600).ns(), 1'000'000'000);
    EXPECT_EQ(tick_time(600LL * 86'400LL, 600).ns(), 86'400'000'000'000LL);
}

TEST(Time, TickTimeDoesNotOverflowAfterAHundredYears)
{
    constexpr std::int64_t seconds{100LL * 365LL * 86'400LL};
    static_assert(tick_time(seconds * 1000LL, 1000).ns() == seconds * 1'000'000'000LL);
}

TEST(Time, TickTimeIsStrictlyIncreasing)
{
    for (const std::int32_t rate : {7, 30, 600, 1'000'000})
    {
        for (std::int64_t tick{1}; tick < 5000; ++tick)
        {
            ASSERT_GT(tick_time(tick, rate).ns(), tick_time(tick - 1, rate).ns());
        }
    }
}

TEST(Identifier, KindsAreNotInterchangeable)
{
    static_assert(!std::is_convertible_v<Component_id, Property_id>);
    EXPECT_EQ(Component_id{3U}, Component_id{3U});
    EXPECT_NE(Component_id{3U}, Component_id{4U});
}

TEST(Unit, ConvertsToSi)
{
    EXPECT_DOUBLE_EQ(to_si(find_unit("deg").value(), 180.0), 3.14159265358979323846);
    EXPECT_DOUBLE_EQ(to_si(find_unit("degC").value(), 15.0), 288.15);
    EXPECT_DOUBLE_EQ(to_si(find_unit("kt").value(), 3600.0), 1852.0);
    EXPECT_DOUBLE_EQ(to_si(find_unit("km/h").value(), 36.0), 10.0);
    EXPECT_DOUBLE_EQ(to_si(find_unit("ms").value(), 500.0), 0.5);
}

TEST(Unit, DistinguishesDimensions)
{
    EXPECT_TRUE(is_same_dimension(find_unit("deg").value(), find_unit("rad").value()));
    EXPECT_FALSE(is_same_dimension(find_unit("rad").value(), find_unit("1").value()));
    EXPECT_FALSE(is_same_dimension(find_unit("rad/s").value(), find_unit("Hz").value()));
    EXPECT_TRUE(is_si(find_unit("rad").value()));
    EXPECT_FALSE(is_si(find_unit("deg").value()));
    EXPECT_FALSE(is_si(find_unit("degC").value()));
}

TEST(Unit, UnknownSymbolIsReported)
{
    EXPECT_EQ(find_unit("furlong").status().code(), Status_code::not_found);
    EXPECT_EQ(find_unit("").status().code(), Status_code::not_found);
    EXPECT_EQ(find_unit("M").status().code(), Status_code::not_found);
}

TEST(Unit, ConstantsMatchTheTable)
{
    for (const Unit& unit :
         {Units::one, Units::meter, Units::second, Units::radian, Units::meter_per_second, Units::radian_per_second})
    {
        ASSERT_TRUE(find_unit(unit.symbol).is_ok()) << unit.symbol;
        EXPECT_TRUE(is_si(unit)) << unit.symbol;
        EXPECT_TRUE(is_same_dimension(unit, find_unit(unit.symbol).value())) << unit.symbol;
    }
}

TEST(Unit, FindsTheSiUnit)
{
    EXPECT_EQ(si_unit_for(find_unit("deg").value()).symbol, "rad");
    EXPECT_EQ(si_unit_for(find_unit("rpm").value()).symbol, "rad/s");
    EXPECT_EQ(si_unit_for(find_unit("km/h").value()).symbol, "m/s");
    EXPECT_EQ(si_unit_for(find_unit("%").value()).symbol, "1");
}
