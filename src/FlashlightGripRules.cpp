#include "FlashlightGripRules.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ImFl::grip_rules
{
    /**
     * The angle between the controller's top (its local +Z) and world up, in degrees, from the world Z of that top:
     * 0 is top up (the Forward grip), 180 top down (the Overhand fist, where the wrist flips the controller around its
     * barrel). The clamp guards acos against a matrix transform's overshoot of [-1, 1].
     */
    float tiltDegrees(const float controllerTopWorldZ)
    {
        return std::acos(std::clamp(controllerTopWorldZ, -1.0f, 1.0f)) * 180.0f / std::numbers::pi_v<float>;
    }

    /**
     * The grip style after a frame of the given tilt (degrees): Forward switches to Overhand past overhandTiltDegrees,
     * and Overhand back to Forward only below it less hysteresisDegrees, a deadband that keeps a tilt near the
     * threshold from flipping the grip every frame.
     */
    FlashlightGripStyle nextGripStyle(const FlashlightGripStyle current, const float tiltDegrees, const float overhandTiltDegrees, const float hysteresisDegrees)
    {
        if (current == FlashlightGripStyle::Forward) {
            return tiltDegrees > overhandTiltDegrees ? FlashlightGripStyle::Overhand : FlashlightGripStyle::Forward;
        }
        return tiltDegrees < overhandTiltDegrees - hysteresisDegrees ? FlashlightGripStyle::Forward : FlashlightGripStyle::Overhand;
    }
}
