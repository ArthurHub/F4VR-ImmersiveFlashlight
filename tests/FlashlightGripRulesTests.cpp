#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>

#include "FlashlightGripRules.h"

// How the player holds the flashlight in hand, told from the controller's tilt: src/FlashlightGripRules.cpp.

using ImFl::FlashlightGripStyle;
namespace rules = ImFl::grip_rules;

namespace
{
    // the shipped thresholds, fFlashlightGripOverhandTiltDegrees and fFlashlightGripHysteresisDegrees
    constexpr float OVERHAND_TILT = 120.0f;
    constexpr float HYSTERESIS = 30.0f;

    bool near(const float left, const float right)
    {
        return std::abs(left - right) < 0.01f;
    }

    /**
     * The grip after each tilt in turn, from the given one.
     */
    FlashlightGripStyle afterTilts(FlashlightGripStyle style, const std::initializer_list<float> tilts)
    {
        for (const auto tilt : tilts) {
            style = rules::nextGripStyle(style, tilt, OVERHAND_TILT, HYSTERESIS);
        }
        return style;
    }
}

TEST_CASE("Grip: the tilt is the angle of the controller's top from world up")
{
    CHECK(near(rules::tiltDegrees(1.0f), 0.0f));
    CHECK(near(rules::tiltDegrees(0.0f), 90.0f));
    CHECK(near(rules::tiltDegrees(-1.0f), 180.0f));
    CHECK(near(rules::tiltDegrees(std::cos(120.0f * std::numbers::pi_v<float> / 180.0f)), 120.0f));

    // a matrix transform's overshoot past [-1, 1] is the end it passed
    CHECK(near(rules::tiltDegrees(1.0001f), 0.0f));
    CHECK(near(rules::tiltDegrees(-1.0001f), 180.0f));
}

TEST_CASE("Grip: the forward grip turns overhand past the threshold")
{
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Forward, 119.0f, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Forward);
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Forward, OVERHAND_TILT, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Forward);
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Forward, 121.0f, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Overhand);
}

TEST_CASE("Grip: the overhand grip turns forward only below the threshold less the hysteresis")
{
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Overhand, 100.0f, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Overhand);
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Overhand, 90.0f, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Overhand);
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Overhand, 89.0f, OVERHAND_TILT, HYSTERESIS) == FlashlightGripStyle::Forward);
}

TEST_CASE("Grip: a tilt wavering in the deadband keeps the grip it has")
{
    CHECK(afterTilts(FlashlightGripStyle::Forward, { 100.0f, 118.0f, 95.0f, 119.0f }) == FlashlightGripStyle::Forward);
    CHECK(afterTilts(FlashlightGripStyle::Forward, { 125.0f, 100.0f, 118.0f, 95.0f }) == FlashlightGripStyle::Overhand);
    CHECK(afterTilts(FlashlightGripStyle::Forward, { 125.0f, 100.0f, 80.0f, 110.0f }) == FlashlightGripStyle::Forward);
}

TEST_CASE("Grip: with no hysteresis the grip follows the threshold both ways")
{
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Forward, 121.0f, OVERHAND_TILT, 0.0f) == FlashlightGripStyle::Overhand);
    CHECK(rules::nextGripStyle(FlashlightGripStyle::Overhand, 119.0f, OVERHAND_TILT, 0.0f) == FlashlightGripStyle::Forward);
}
