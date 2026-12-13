#pragma once

#include "ShadowDistanceRules.h"

namespace ImFl
{
    /**
     * Extends the renderer's shadow distance to the active beam's radius while the light is on with shadows, so a
     * shadowed beam isn't cut off at the game's shadow distance (fShadowDistance:Display), and writes the game's own
     * value back once the light is off. Game thread.
     */
    class ShadowDistance
    {
    public:
        static void onFrameUpdate();

        [[nodiscard]] static const shadow_distance::Extension& getExtension()
        {
            return _extension;
        }

    private:
        static inline shadow_distance::Extension _extension;
    };
}
