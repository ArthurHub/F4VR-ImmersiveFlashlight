#include <catch2/catch_test_macros.hpp>

#include "FlashlightLocationRules.h"

// Where the light goes for the configured location and the game's state: src/FlashlightLocationRules.cpp.

using ImFl::FlashlightConfigLocation;
using ImFl::FlashlightLocation;
namespace rules = ImFl::location_rules;

namespace
{
    /**
     * A game state of the test's choosing: out of power armor, nothing equipped, both hands free and the head allowed.
     * It counts the asks of the weapon's lamp, which searches the weapon's nodes in the game.
     */
    struct Facts final : ImFl::LocationFacts
    {
        bool inPowerArmor = false;
        bool weaponEquipped = false;
        bool unarmedDrawn = false;
        bool weaponOneHandedInOffhand = false;
        bool twoHandedGrip = false;
        bool weaponCarriedByOffhand = false;
        bool offhandHoldingWeapon = false;
        bool primaryHandFreeOfWeapon = true;
        bool headAllowed = true;
        bool weaponCanCarry = false;
        mutable int weaponCarryAsks = 0;

        bool isInPowerArmor() const override { return inPowerArmor; }
        bool isWeaponEquipped() const override { return weaponEquipped; }
        bool isUnarmedWeaponDrawn() const override { return unarmedDrawn; }
        bool isWeaponOneHandedInOffhand() const override { return weaponOneHandedInOffhand; }
        bool isTwoHandedGripActive() const override { return twoHandedGrip; }
        bool isWeaponCarriedByOffhand() const override { return weaponCarriedByOffhand; }
        bool isOffhandHoldingWeapon() const override { return offhandHoldingWeapon; }
        bool isPrimaryHandFreeOfWeapon() const override { return primaryHandFreeOfWeapon; }
        bool isHeadFlashlightAllowed() const override { return headAllowed; }

        bool canWeaponCarryFlashlight() const override
        {
            weaponCarryAsks++;
            return weaponCanCarry;
        }
    };

    /**
     * A drawn weapon in the primary hand, which can carry the light.
     */
    Facts weaponInPrimaryHand()
    {
        Facts facts;
        facts.weaponEquipped = true;
        facts.primaryHandFreeOfWeapon = false;
        facts.weaponCanCarry = true;
        return facts;
    }
}

TEST_CASE("Location: the head config is the head, or the power-armor head in power armor")
{
    Facts facts;
    CHECK(rules::requestedLocation(FlashlightConfigLocation::OnHead, false, facts) == FlashlightLocation::OnHead);

    facts.inPowerArmor = true;
    CHECK(rules::requestedLocation(FlashlightConfigLocation::OnHead, false, facts) == FlashlightLocation::OnPAHead);
}

TEST_CASE("Location: the offhand config is the offhand, unless the offhand is on the weapon")
{
    auto facts = weaponInPrimaryHand();
    CHECK(rules::requestedLocation(FlashlightConfigLocation::InOffhand, false, facts) == FlashlightLocation::InOffhand);

    SECTION("a two-handed grip mounts the light on the weapon")
    {
        facts.twoHandedGrip = true;
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InOffhand, false, facts) == FlashlightLocation::OnWeapon);
    }
    SECTION("a weapon the offhand carries with its firing grip detached keeps the light on it")
    {
        facts.weaponCarriedByOffhand = true;
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InOffhand, false, facts) == FlashlightLocation::OnWeapon);
    }
    SECTION("a weapon the offhand carries one-handed leaves the light to the free primary hand")
    {
        facts.weaponOneHandedInOffhand = true;
        facts.weaponCarriedByOffhand = true;
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InOffhand, false, facts) == FlashlightLocation::InPrimaryHand);
    }
}

TEST_CASE("Location: the primary-hand config is the weapon when one is drawn, else the hand")
{
    Facts facts;
    CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, false, facts) == FlashlightLocation::InPrimaryHand);

    facts = weaponInPrimaryHand();
    CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, false, facts) == FlashlightLocation::OnWeapon);

    SECTION("bare fists hold the light")
    {
        facts.unarmedDrawn = true;
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, false, facts) == FlashlightLocation::InPrimaryHand);
    }
    SECTION("the light put in the hand the offhand's weapon freed stays there for that carry")
    {
        facts.weaponCarriedByOffhand = true;
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, false, facts) == FlashlightLocation::OnWeapon);
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, true, facts) == FlashlightLocation::InPrimaryHand);
    }
    SECTION("the freed hand counts only while the offhand carries the weapon")
    {
        CHECK(rules::requestedLocation(FlashlightConfigLocation::InPrimaryHand, true, facts) == FlashlightLocation::OnWeapon);
    }
}

TEST_CASE("Location: a location is available when the light may take it")
{
    Facts facts;
    CHECK(rules::isAvailable(FlashlightLocation::OnHead, facts));
    CHECK(rules::isAvailable(FlashlightLocation::OnPAHead, facts));
    CHECK(rules::isAvailable(FlashlightLocation::InOffhand, facts));
    CHECK(rules::isAvailable(FlashlightLocation::InPrimaryHand, facts));
    CHECK_FALSE(rules::isAvailable(FlashlightLocation::OnWeapon, facts));

    facts.headAllowed = false;
    facts.twoHandedGrip = true;
    facts.weaponEquipped = true;
    facts.primaryHandFreeOfWeapon = false;
    CHECK_FALSE(rules::isAvailable(FlashlightLocation::OnHead, facts));
    CHECK(rules::isAvailable(FlashlightLocation::OnPAHead, facts));
    CHECK_FALSE(rules::isAvailable(FlashlightLocation::InOffhand, facts));
    CHECK_FALSE(rules::isAvailable(FlashlightLocation::InPrimaryHand, facts));

    facts.unarmedDrawn = true;
    CHECK(rules::isAvailable(FlashlightLocation::InPrimaryHand, facts));

    facts.twoHandedGrip = false;
    facts.offhandHoldingWeapon = true;
    CHECK_FALSE(rules::isAvailable(FlashlightLocation::InOffhand, facts));

    facts.weaponCanCarry = true;
    CHECK(rules::isAvailable(FlashlightLocation::OnWeapon, facts));
}

TEST_CASE("Location: the requested location is taken when available, and with no fallback nothing else is")
{
    auto facts = weaponInPrimaryHand();
    CHECK(rules::resolve(FlashlightConfigLocation::InPrimaryHand, false, false, facts) == FlashlightLocation::OnWeapon);

    // a weapon with no lamp where one is required
    facts.weaponCanCarry = false;
    CHECK(rules::resolve(FlashlightConfigLocation::InPrimaryHand, false, false, facts) == std::nullopt);

    facts.headAllowed = false;
    CHECK(rules::resolve(FlashlightConfigLocation::OnHead, false, false, facts) == std::nullopt);
}

TEST_CASE("Location: with the fallback, the first available of the head, the offhand, the primary hand and the weapon")
{
    auto facts = weaponInPrimaryHand();
    facts.weaponCanCarry = false;

    CHECK(rules::resolve(FlashlightConfigLocation::InPrimaryHand, false, true, facts) == FlashlightLocation::OnHead);

    facts.headAllowed = false;
    CHECK(rules::resolve(FlashlightConfigLocation::InPrimaryHand, false, true, facts) == FlashlightLocation::InOffhand);

    SECTION("in power armor the head always is")
    {
        facts.inPowerArmor = true;
        CHECK(rules::resolve(FlashlightConfigLocation::InPrimaryHand, false, true, facts) == FlashlightLocation::OnPAHead);
    }
    SECTION("a headgear requirement not met moves the head light to a free hand")
    {
        CHECK(rules::resolve(FlashlightConfigLocation::OnHead, false, true, facts) == FlashlightLocation::InOffhand);
    }
    SECTION("the weapon when it is the only place left")
    {
        facts.twoHandedGrip = true;
        facts.weaponCanCarry = true;
        CHECK(rules::resolve(FlashlightConfigLocation::OnHead, false, true, facts) == FlashlightLocation::OnWeapon);
    }
    SECTION("nothing when no location is available")
    {
        facts.twoHandedGrip = true;
        CHECK(rules::resolve(FlashlightConfigLocation::OnHead, false, true, facts) == std::nullopt);
    }
}

TEST_CASE("Location: the weapon's lamp is not asked when an earlier location is taken")
{
    const auto facts = weaponInPrimaryHand();

    CHECK(rules::resolve(FlashlightConfigLocation::OnHead, false, true, facts) == FlashlightLocation::OnHead);
    CHECK(rules::resolve(FlashlightConfigLocation::InOffhand, false, true, facts) == FlashlightLocation::InOffhand);
    CHECK(facts.weaponCarryAsks == 0);
}
