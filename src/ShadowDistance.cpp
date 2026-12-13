#include "ShadowDistance.h"

#include <cmath>

#include "Config.h"
#include "FlashlightState.h"
#include "Utils.h"

namespace ImFl
{
    /**
     * Every frame: the renderer culls a shadowed light's geometry and shading past its shadow distance, which it copies
     * from the INI setting once at startup, so a shadowed beam ends there whatever its radius. Write the distance the
     * beam needs into the renderer (RE::VRShadowSystem) each frame while it needs it, after another mod that writes
     * its own value there (Shadow Boost does, every frame) and before the frame renders.
     */
    void ShadowDistance::onFrameUpdate()
    {
        auto* shadowSystem = RE::VRShadowSystem::GetSingleton();
        if (!shadowSystem) {
            return;
        }

        std::optional<float> beamRadius;
        if (g_config.extendShadowDistanceToBeam && Utils::areFlashlightShadowsEnabled() && Utils::isFlashlightOn() && FlashlightState::flashlightRadius) {
            beamRadius = static_cast<float>(*FlashlightState::flashlightRadius);
        }

        const bool wasActive = _extension.active;
        const auto squared = shadow_distance::nextShadowDistanceSquared(_extension, shadowSystem->GetShadowDistanceSquared(), beamRadius);
        if (!squared) {
            return;
        }
        shadowSystem->GetShadowDistanceSquared() = *squared;
        shadowSystem->GetShadowDistance() = std::sqrt(*squared);
        if (wasActive != _extension.active) {
            logger::info("Shadow distance {} {:.0f}", _extension.active ? "extended to the beam:" : "restored to", std::sqrt(*squared));
        }
    }
}
