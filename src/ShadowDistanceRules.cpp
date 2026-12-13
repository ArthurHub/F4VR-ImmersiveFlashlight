#include "ShadowDistanceRules.h"

#include <algorithm>
#include <cmath>

namespace
{
    /**
     * Whether two squared distances are the same value, as one float written and read back is: relative, since the
     * values run to the hundreds of millions.
     */
    bool sameValue(const float left, const float right)
    {
        return std::abs(left - right) <= 1e-5f * (std::max)({ 1.0f, std::abs(left), std::abs(right) });
    }
}

namespace ImFl::shadow_distance
{
    /**
     * The shadow distance squared to write to the renderer this frame, or none to leave it alone. beamRadius is the
     * active beam's radius while it should cast shadows to its end (light on, shadows on, the extension on), else none.
     * While extending, the renderer gets at least the beam's radius, squared, and never less than the floor: a value
     * found there other than the one last written is someone else's (another mod, as Shadow Boost restoring its own
     * every frame), and becomes the floor. Once the beam no longer needs it, the floor is written back once.
     */
    std::optional<float> nextShadowDistanceSquared(Extension& extension, const float currentSquared, const std::optional<float> beamRadius)
    {
        if (!beamRadius) {
            if (!extension.active) {
                return std::nullopt;
            }
            extension.active = false;
            return extension.floorSquared;
        }

        if (!extension.active || !sameValue(currentSquared, extension.written)) {
            extension.floorSquared = currentSquared;
        }
        extension.active = true;
        extension.written = (std::max)(extension.floorSquared, *beamRadius * *beamRadius);
        return extension.written;
    }
}
