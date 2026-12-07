#include "FlashlightLocationRules.h"

namespace ImFl::location_rules
{
    /**
     * The location the config asks for in the given game state, whether or not it is available.
     * A hand config mounts the light on the weapon when the weapon occupies that hand (config InOffhand: a two-handed
     * grip). A weapon carried one-handed in the offhand leaves the primary hand free, so either hand config holds the
     * light in the primary hand. A weapon carried by the offhand with the firing grip detached (can't be fired)
     * keeps the light on the weapon like a two-handed hold, unless it was put in the free primary hand
     * (heldInFreePrimaryHand).
     */
    FlashlightLocation requestedLocation(const FlashlightConfigLocation configLocation, const bool heldInFreePrimaryHand, const LocationFacts& facts)
    {
        if (configLocation == FlashlightConfigLocation::OnHead) {
            return facts.isInPowerArmor() ? FlashlightLocation::OnPAHead : FlashlightLocation::OnHead;
        }

        // The weapon rides one-handed in the offhand and the primary hand is free: hold the light there.
        if (facts.isWeaponOneHandedInOffhand()) {
            return FlashlightLocation::InPrimaryHand;
        }

        if (configLocation == FlashlightConfigLocation::InOffhand) {
            // Unless the offhand grips a two-handed weapon, it holds the light.
            if (!facts.isTwoHandedGripActive() && !facts.isWeaponCarriedByOffhand()) {
                return FlashlightLocation::InOffhand;
            }
        } else if (!facts.isWeaponEquipped() || facts.isUnarmedWeaponDrawn() || (heldInFreePrimaryHand && facts.isWeaponCarriedByOffhand())) {
            // config InPrimaryHand: an empty hand (nothing drawn) or bare fists holds the light itself, as does the
            // freed hand the light was put in while the offhand carries the weapon.
            return FlashlightLocation::InPrimaryHand;
        }

        // The weapon occupies the hand: mount the light on it.
        return FlashlightLocation::OnWeapon;
    }

    /**
     * Whether the light may take the given location now: the head needs the headgear requirement met (the PA head
     * always may), a hand must be free of the weapon (bare fists hold the light), and the weapon must be drawn and
     * may carry the light.
     */
    bool isAvailable(const FlashlightLocation location, const LocationFacts& facts)
    {
        switch (location) {
        case FlashlightLocation::OnHead:
            return facts.isHeadFlashlightAllowed();
        case FlashlightLocation::OnPAHead:
            return true;
        case FlashlightLocation::InOffhand:
            return !facts.isTwoHandedGripActive() && !facts.isOffhandHoldingWeapon();
        case FlashlightLocation::InPrimaryHand:
            return !facts.isWeaponEquipped() || facts.isUnarmedWeaponDrawn() || facts.isPrimaryHandFreeOfWeapon();
        case FlashlightLocation::OnWeapon:
            return facts.canWeaponCarryFlashlight();
        default:
            return false;
        }
    }

    /**
     * Where the light goes, or nullopt when it has nowhere to go. The requested location (requestedLocation()) is
     * taken when available, else, with the restriction fallback on, the first available of the head, the offhand,
     * the free primary hand, then the weapon.
     */
    std::optional<FlashlightLocation> resolve(const FlashlightConfigLocation configLocation, const bool heldInFreePrimaryHand, const bool restrictionFallback,
        const LocationFacts& facts)
    {
        const auto requested = requestedLocation(configLocation, heldInFreePrimaryHand, facts);
        if (!restrictionFallback) {
            return isAvailable(requested, facts) ? std::optional(requested) : std::nullopt;
        }

        const auto headLocation = facts.isInPowerArmor() ? FlashlightLocation::OnPAHead : FlashlightLocation::OnHead;
        for (const auto location : { requested, headLocation, FlashlightLocation::InOffhand, FlashlightLocation::InPrimaryHand, FlashlightLocation::OnWeapon }) {
            if (isAvailable(location, facts)) {
                return location;
            }
        }
        return std::nullopt;
    }
}
