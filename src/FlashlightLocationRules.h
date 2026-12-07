#pragma once

#include <cstdint>
#include <optional>

// Where the light goes for the configured location and the game's state: plain std, so it is unit tested.

namespace ImFl
{
    /**
     * The possible flashlight locations in-game.
     */
    enum class FlashlightLocation : std::uint8_t
    {
        OnHead = 0,
        OnPAHead,
        InOffhand,
        InPrimaryHand,
        OnWeapon
    };

    enum class FlashlightConfigLocation : std::uint8_t
    {
        OnHead = 0,
        InOffhand,
        InPrimaryHand
    };

    /**
     * The game state the light's location depends on. Each is asked only when the rules need it, as some search the
     * weapon's nodes, and the location is resolved every frame.
     */
    class LocationFacts
    {
    public:
        virtual ~LocationFacts() = default;

        virtual bool isInPowerArmor() const = 0;
        // a weapon is equipped, drawn or not
        virtual bool isWeaponEquipped() const = 0;
        // the drawn weapon is bare fists
        virtual bool isUnarmedWeaponDrawn() const = 0;
        // the offhand carries the weapon one-handed, its firing grip on it, and the primary hand is free
        virtual bool isWeaponOneHandedInOffhand() const = 0;
        // the offhand grips the foregrip of a weapon the primary hand holds
        virtual bool isTwoHandedGripActive() const = 0;
        // the offhand carries the weapon, whether or not it can be fired
        virtual bool isWeaponCarriedByOffhand() const = 0;
        virtual bool isOffhandHoldingWeapon() const = 0;
        virtual bool isPrimaryHandFreeOfWeapon() const = 0;
        // the headgear requirement is met (always in power armor)
        virtual bool isHeadFlashlightAllowed() const = 0;
        // the weapon is drawn and may carry the light (its lamp requirement met)
        virtual bool canWeaponCarryFlashlight() const = 0;
    };

    namespace location_rules
    {
        FlashlightLocation requestedLocation(FlashlightConfigLocation configLocation, bool heldInFreePrimaryHand, const LocationFacts& facts);
        bool isAvailable(FlashlightLocation location, const LocationFacts& facts);
        std::optional<FlashlightLocation> resolve(FlashlightConfigLocation configLocation, bool heldInFreePrimaryHand, bool restrictionFallback, const LocationFacts& facts);
    }
}
