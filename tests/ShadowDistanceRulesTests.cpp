#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "ShadowDistanceRules.h"

// How far the renderer's shadow distance is extended to the beam: src/ShadowDistanceRules.cpp.

namespace rules = ImFl::shadow_distance;

namespace
{
    bool near(const float left, const float right)
    {
        return std::abs(left - right) <= 1e-5f * std::abs(right);
    }

    constexpr float SQUARED_3000 = 3000.0f * 3000.0f;
    constexpr float SQUARED_14000 = 14000.0f * 14000.0f;
}

TEST_CASE("ShadowDistance: nothing is written while the beam doesn't need it")
{
    rules::Extension extension;
    CHECK_FALSE(rules::nextShadowDistanceSquared(extension, SQUARED_3000, std::nullopt).has_value());
    CHECK_FALSE(extension.active);
}

TEST_CASE("ShadowDistance: the beam's radius extends a shorter shadow distance, and the player's comes back after")
{
    rules::Extension extension;
    auto written = rules::nextShadowDistanceSquared(extension, SQUARED_3000, 14000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, SQUARED_14000));

    // the next frame finds its own value there, and keeps writing it
    written = rules::nextShadowDistanceSquared(extension, *written, 14000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, SQUARED_14000));

    // the light goes off: the player's distance is written back once, then nothing
    written = rules::nextShadowDistanceSquared(extension, *written, std::nullopt);
    REQUIRE(written.has_value());
    CHECK(near(*written, SQUARED_3000));
    CHECK_FALSE(rules::nextShadowDistanceSquared(extension, *written, std::nullopt).has_value());
}

TEST_CASE("ShadowDistance: a longer shadow distance than the beam is kept")
{
    rules::Extension extension;
    const auto written = rules::nextShadowDistanceSquared(extension, SQUARED_14000, 3000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, SQUARED_14000));
}

TEST_CASE("ShadowDistance: the beam's radius follows the beam as it is tuned")
{
    rules::Extension extension;
    auto written = rules::nextShadowDistanceSquared(extension, SQUARED_3000, 5000.0f);
    written = rules::nextShadowDistanceSquared(extension, *written, 9000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, 9000.0f * 9000.0f));
    written = rules::nextShadowDistanceSquared(extension, *written, 4000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, 4000.0f * 4000.0f));
}

TEST_CASE("ShadowDistance: a value another mod writes back each frame is the floor, and the beam still wins")
{
    rules::Extension extension;
    rules::nextShadowDistanceSquared(extension, SQUARED_3000, 14000.0f);

    // another mod restores 3000 between frames: still the floor, and the beam's radius is written over it
    auto written = rules::nextShadowDistanceSquared(extension, SQUARED_3000, 14000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, SQUARED_14000));

    // another mod raises it past the beam: that is kept, and written back when the light goes off
    const float squared20000 = 20000.0f * 20000.0f;
    written = rules::nextShadowDistanceSquared(extension, squared20000, 14000.0f);
    REQUIRE(written.has_value());
    CHECK(near(*written, squared20000));
    written = rules::nextShadowDistanceSquared(extension, *written, std::nullopt);
    REQUIRE(written.has_value());
    CHECK(near(*written, squared20000));
}
