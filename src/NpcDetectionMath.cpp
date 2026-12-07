#include "NpcDetectionMath.h"

#include <algorithm>
#include <cmath>

namespace ImFl::npc_detection
{
    /**
     * The beam's strength at the given distance: linear falloff over the beam's full visual radius times its fade
     * (intensity), clamped to [STRENGTH_FLOOR, STRENGTH_CAP]. Per-location, so the head lamp / hand torch / weapon lamp
     * differ even though the detection reach is capped the same for all of them. A radius of 0 is the floor.
     */
    float beamStrength(const float distance, const float beamRadius, const float beamFade)
    {
        const float falloff = beamRadius > 0 ? (std::max)(0.0f, 1.0f - distance / beamRadius) : 0.0f;
        return std::clamp(falloff * beamFade, STRENGTH_FLOOR, STRENGTH_CAP);
    }

    /**
     * Where a beam strength sits within its own [STRENGTH_FLOOR, STRENGTH_CAP] band, as 0-1.
     * Not the sound level's normalization: that one saturates as soon as strength reaches 1, which over a 7000-unit
     * beam radius happens tens of metres out and leaves no gradient to shape.
     */
    float beamStrength01(const float strength)
    {
        return std::clamp((strength - STRENGTH_FLOOR) / (STRENGTH_CAP - STRENGTH_FLOOR), 0.0f, 1.0f);
    }

    /**
     * A detection event's sound level scaled by the beam's strength at its target, truncated.
     */
    int scaledSoundLevel(const int baseLevel, const float strength)
    {
        return static_cast<int>(static_cast<float>(baseLevel) * strength);
    }

    /**
     * The player's light level a direct hit of the given 0-1 strength justifies: minLevel to maxLevel, shaped by the
     * curve (1 linear, higher needs a closer, brighter hit to reach the top; at least 0.01).
     */
    float lightLevelPeak(const float strength01, const float minLevel, const float maxLevel, const float curve)
    {
        return std::lerp(minLevel, maxLevel, std::pow(strength01, (std::max)(0.01f, curve)));
    }

    /**
     * The light level a hit's peak still justifies after elapsedMs: held at full for holdMs (one detection tick), then
     * faded linearly to 0 over decayMs (at least 1). Hits only arrive on the throttled tick, so without the hold the
     * value would decay and snap back every tick, a sawtooth that reads as the beam flickering.
     */
    float decayedLightLevel(const float peak, const std::uint64_t elapsedMs, const int holdMs, const float decayMs)
    {
        if (peak <= 0) {
            return 0;
        }
        const auto hold = static_cast<std::uint64_t>((std::max)(0, holdMs));
        if (elapsedMs <= hold) {
            return peak;
        }
        const float faded = 1.0f - static_cast<float>(elapsedMs - hold) / (std::max)(1.0f, decayMs);
        return faded > 0 ? peak * faded : 0.0f;
    }
}
