#pragma once

#include <cstdint>

// How the player holds the flashlight in hand, told from the controller's tilt: plain std, so it is unit tested.

namespace ImFl
{
    /**
     * How the player is holding the flashlight in-hand.
     * Forward: thumb-up grip, controller forward axis ~aligned with light direction.
     * Overhand: fist grip (ice-pick style), controller forward axis ~pointing down/back, light still forward.
     */
    enum class FlashlightGripStyle : std::uint8_t
    {
        Forward = 0,
        Overhand
    };

    namespace grip_rules
    {
        float tiltDegrees(float controllerTopWorldZ);
        FlashlightGripStyle nextGripStyle(FlashlightGripStyle current, float tiltDegrees, float overhandTiltDegrees, float hysteresisDegrees);
    }
}
