#pragma once

#include <cstdint>

// How alarming the beam is to NPCs: its strength at a distance, the sound level and light level that follow, and the
// light level's fade. Plain std, so it is unit tested; NpcDetectionHandler applies it.

namespace ImFl::npc_detection
{
    // The beam's strength is floored so any touch within the detection reach still registers, and capped so a bright
    // close-up beam can exceed the configured base level without running away.
    constexpr float STRENGTH_FLOOR = 0.25f;
    constexpr float STRENGTH_CAP = 1.5f;

    float beamStrength(float distance, float beamRadius, float beamFade);
    float beamStrength01(float strength);
    int scaledSoundLevel(int baseLevel, float strength);
    float lightLevelPeak(float strength01, float minLevel, float maxLevel, float curve);
    float decayedLightLevel(float peak, std::uint64_t elapsedMs, int holdMs, float decayMs);
}
