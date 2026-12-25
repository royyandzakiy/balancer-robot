// Parameter table: unique ids and names, bounds, defaults inside bounds
#include "core/params/params.hpp"
#include <gtest/gtest.h>
#include <limits>
#include <set>
#include <string>

using namespace balancer;

namespace {

TEST(Params, IdsAndNamesAreUnique) {
    std::set<std::uint16_t> ids;
    std::set<std::string_view> names;
    for (const auto &def : kParamTable) {
        EXPECT_TRUE(ids.insert(def.id).second) << def.id;
        EXPECT_TRUE(names.insert(def.name).second) << def.name;
    }
}

TEST(Params, DefaultsAreWithinBounds) {
    Params params;
    for (const auto &def : kParamTable) {
        const float value = def.ref(params);
        EXPECT_GE(value, def.min) << def.name;
        EXPECT_LE(value, def.max) << def.name;
    }
}

TEST(Params, SetAndGetById) {
    Params params;
    const auto *def = find_param("pitch.kp");
    ASSERT_NE(def, nullptr);
    ASSERT_TRUE(set_param(params, def->id, 12.5f));
    EXPECT_FLOAT_EQ(params.pitch.kp, 12.5f);
    EXPECT_FLOAT_EQ(*get_param(params, def->id), 12.5f);
}

TEST(Params, RejectsUnknownAndOutOfRange) {
    Params params;
    EXPECT_EQ(set_param(params, 9999, 1.0f).error(), make_error_code(Errc::UnknownParam));
    EXPECT_EQ(set_param(params, find_param("pitch.kp")->id, -1.0f).error(), make_error_code(Errc::OutOfRange));
    EXPECT_EQ(set_param(params, find_param("pitch.kp")->id, std::numeric_limits<float>::quiet_NaN()).error(),
        make_error_code(Errc::OutOfRange));
    EXPECT_FLOAT_EQ(params.pitch.kp, Params{}.pitch.kp);
}

TEST(Errors, MessageDescribesTheCode) {
    EXPECT_EQ(make_error_code(Errc::OutOfRange).message(), "value out of range");
    EXPECT_EQ(std::error_code(42, make_error_code(Errc::Io).category()).message(), "unknown error 42");
}

} // namespace
