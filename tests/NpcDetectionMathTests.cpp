#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "NpcDetectionMath.h"

// How alarming the beam is to NPCs: src/NpcDetectionMath.cpp.

namespace math = ImFl::npc_detection;

namespace
{
    bool near(const float left, const float right)
    {
        return std::abs(left - right) < 0.001f;
    }
}

TEST_CASE("NpcDetection: the beam's strength falls off over its radius, times its fade, within the floor and cap")
{
    // a hand torch: radius 6000, fade 1.3
    CHECK(near(math::beamStrength(0.0f, 6000.0f, 1.3f), 1.3f));
    CHECK(near(math::beamStrength(3000.0f, 6000.0f, 1.3f), 0.65f));

    // the floor: any touch still registers, past the radius too
    CHECK(near(math::beamStrength(5900.0f, 6000.0f, 1.3f), math::STRENGTH_FLOOR));
    CHECK(near(math::beamStrength(9000.0f, 6000.0f, 1.3f), math::STRENGTH_FLOOR));

    // the cap: a very bright beam close up
    CHECK(near(math::beamStrength(0.0f, 6000.0f, 3.0f), math::STRENGTH_CAP));

    // a radius of 0 is the floor, with no division by it
    CHECK(near(math::beamStrength(100.0f, 0.0f, 1.3f), math::STRENGTH_FLOOR));
}

TEST_CASE("NpcDetection: a strength is placed in its floor-to-cap band as 0-1")
{
    CHECK(near(math::beamStrength01(math::STRENGTH_FLOOR), 0.0f));
    CHECK(near(math::beamStrength01(math::STRENGTH_CAP), 1.0f));
    CHECK(near(math::beamStrength01((math::STRENGTH_FLOOR + math::STRENGTH_CAP) / 2), 0.5f));
    CHECK(near(math::beamStrength01(0.0f), 0.0f));
    CHECK(near(math::beamStrength01(5.0f), 1.0f));
}

TEST_CASE("NpcDetection: a sound level is the base level times the strength, truncated")
{
    CHECK(math::scaledSoundLevel(100, 1.0f) == 100);
    CHECK(math::scaledSoundLevel(100, math::STRENGTH_FLOOR) == 25);
    CHECK(math::scaledSoundLevel(100, math::STRENGTH_CAP) == 150);
    CHECK(math::scaledSoundLevel(40, 0.99f) == 39);
    CHECK(math::scaledSoundLevel(0, math::STRENGTH_CAP) == 0);
}

TEST_CASE("NpcDetection: the light level's peak runs from min to max, shaped by the curve")
{
    CHECK(near(math::lightLevelPeak(0.0f, 70.0f, 220.0f, 1.0f), 70.0f));
    CHECK(near(math::lightLevelPeak(1.0f, 70.0f, 220.0f, 1.0f), 220.0f));
    CHECK(near(math::lightLevelPeak(0.5f, 70.0f, 220.0f, 1.0f), 145.0f));

    // a steeper curve needs a stronger hit for the same level, and keeps both ends
    CHECK(near(math::lightLevelPeak(0.5f, 70.0f, 220.0f, 2.0f), 107.5f));
    CHECK(near(math::lightLevelPeak(1.0f, 70.0f, 220.0f, 2.0f), 220.0f));

    // a curve of 0 or less is taken as 0.01, near the top for any hit
    CHECK(math::lightLevelPeak(0.5f, 70.0f, 220.0f, 0.0f) > 215.0f);
}

TEST_CASE("NpcDetection: the light level holds for a tick, then fades to nothing")
{
    constexpr float PEAK = 200.0f;
    constexpr int HOLD_MS = 500;
    constexpr float DECAY_MS = 1000.0f;

    CHECK(near(math::decayedLightLevel(PEAK, 0, HOLD_MS, DECAY_MS), PEAK));
    CHECK(near(math::decayedLightLevel(PEAK, 500, HOLD_MS, DECAY_MS), PEAK));
    CHECK(near(math::decayedLightLevel(PEAK, 1000, HOLD_MS, DECAY_MS), 100.0f));
    CHECK(near(math::decayedLightLevel(PEAK, 1500, HOLD_MS, DECAY_MS), 0.0f));
    CHECK(near(math::decayedLightLevel(PEAK, 60000, HOLD_MS, DECAY_MS), 0.0f));

    // no peak, no level
    CHECK(near(math::decayedLightLevel(0.0f, 0, HOLD_MS, DECAY_MS), 0.0f));

    // a negative hold is none, and a decay under 1 ms is 1 ms
    CHECK(near(math::decayedLightLevel(PEAK, 0, -100, DECAY_MS), PEAK));
    CHECK(near(math::decayedLightLevel(PEAK, 1, -100, 0.0f), 0.0f));
}
