#pragma once

#include <optional>

// How far the renderer's shadow distance is extended to the beam: plain std, so it is unit tested.

namespace ImFl::shadow_distance
{
    /**
     * The extension's state across frames. floorSquared is the shadow distance squared the renderer has without the
     * extension (the player's setting, or what another mod sets it to), and written what the extension wrote last.
     */
    struct Extension
    {
        bool active = false;
        float floorSquared = 0.0f;
        float written = 0.0f;
    };

    std::optional<float> nextShadowDistanceSquared(Extension& extension, float currentSquared, std::optional<float> beamRadius);
}
