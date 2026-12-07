#include "RestrictionHandler.h"

#include "Config.h"
#include "FlashlightState.h"
#include "Utils.h"
#include "core/devbench/DevBench.h"
#include "core/game/DebugInventory.h"
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"

namespace
{
    // the Pip-Boy armor of Fallout4.esm
    constexpr RE::TESFormID PIPBOY_ARMOR_FORM_ID = 0x00021B3B;
}

namespace ImFl
{
    /**
     * Resolve the Immersive head-restriction rule from Config (editor-ID keyword names + (localID, plugin)
     * allow/deny entries) to concrete runtime FormIDs. Keywords are matched by editor ID, which BGSKeyword
     * retains at runtime; allow/deny entries are resolved load-order-independently via LookupForm. Call once
     * after game data is ready, and again on config reload (the lists may have changed). Entries that don't
     * resolve (e.g. a plugin that isn't installed) are simply skipped.
     */
    void RestrictionHandler::resolveForms()
    {
        _headLightKeywordIds.clear();
        _headLightAllowIds.clear();
        _headLightDenyIds.clear();

        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("No data handler — cannot resolve headgear requirement forms");
            return;
        }

        if (!g_config.headLightKeywordNames.empty()) {
            for (const auto* keyword : dataHandler->GetFormArray<RE::BGSKeyword>()) {
                const char* editorId = keyword ? keyword->formEditorID.c_str() : nullptr;
                if (!editorId || !editorId[0]) {
                    continue;
                }
                for (const auto& name : g_config.headLightKeywordNames) {
                    if (name == editorId) {
                        _headLightKeywordIds.insert(keyword->formID);
                        break;
                    }
                }
            }
        }

        for (const auto& [localId, plugin] : g_config.headLightAllowList) {
            if (const auto* form = dataHandler->LookupForm(localId, plugin)) {
                _headLightAllowIds.insert(form->formID);
            }
        }
        for (const auto& [localId, plugin] : g_config.headLightDenyList) {
            if (const auto* form = dataHandler->LookupForm(localId, plugin)) {
                _headLightDenyIds.insert(form->formID);
            }
        }

        logger::info("Resolved headgear requirement forms: {} keyword(s), {} allow, {} deny", _headLightKeywordIds.size(), _headLightAllowIds.size(), _headLightDenyIds.size());

        _weaponFlashlightMeshRequired = resolveWeaponFlashlightMeshRequired();
    }

    /**
     * Resolve Config::weaponFlashlightMeshRequirement to an effective on/off. Enabled is always on, Disabled
     * always off; AutoDetect is on only when one of the configured supported plugins
     * (Config::weaponFlashlightAutoDetectPlugins) is present in the load order. Plugin presence is fixed for
     * the session, so this is resolved once here (re-run on config reload / invalidate) rather than per frame.
     */
    bool RestrictionHandler::resolveWeaponFlashlightMeshRequired()
    {
        switch (g_config.weaponFlashlightMeshRequirement) {
        case FlashlightWeaponMeshRequirement::Enabled:
            return true;
        case FlashlightWeaponMeshRequirement::AutoDetect:
            for (const auto& plugin : g_config.weaponFlashlightAutoDetectPlugins) {
                if (Utils::isPluginLoaded(plugin)) {
                    logger::info("AutoDetect: supported weapon mod '{}' found — weapon-flashlight-mesh requirement on", plugin);
                    return true;
                }
            }
            logger::info("AutoDetect: no supported weapon mod found — weapon-flashlight-mesh requirement off");
            return false;
        case FlashlightWeaponMeshRequirement::Disabled:
        default:
            return false;
        }
    }

    /**
     * Whether the weapon-flashlight-mesh requirement is effectively on (Enabled, or AutoDetect with a
     * supported plugin installed). Cached; resolved by resolveForms() at load and on config reload / invalidate.
     */
    bool RestrictionHandler::isWeaponFlashlightMeshRequired()
    {
        return _weaponFlashlightMeshRequired;
    }

    /**
     * Whether the flashlight exists at all yet: the Pip-Boy is worn. The mod drives the game's headlamp light, which
     * the engine only uses while a worn item carries the headlamp keyword — added to the Pip-Boy at load (see
     * FlashlightMod::addEmbeddedFlashlightKeyword). Before the Pip-Boy is picked up (the Vault 111 tutorial) the
     * engine falls back to the vanilla wrist glow under PipboyLightParentNode, which the mod can neither move nor tune,
     * so there is no flashlight until then. Power armor is exempt: its helmet lamp doesn't depend on the Pip-Boy.
     */
    bool RestrictionHandler::isFlashlightAvailable()
    {
        return isPipboyWorn() || game::isInPowerArmor();
    }

    /**
     * Whether the Pip-Boy armor is among the player's worn biped objects. Scans every editor slot rather than
     * assuming the Pip-Boy's slot. The Pip-Boy can't be unequipped, so once found it is cached until invalidate()
     * (session load can go back to a save from before it was picked up); a miss is never cached.
     */
    bool RestrictionHandler::isPipboyWorn()
    {
        if (_pipboyWorn) {
            return true;
        }
        const auto player = game::getPlayer();
        const auto biped = player ? player->biped.get() : nullptr;
        if (!biped) {
            return false;
        }
        for (int i = 0; i < std::to_underlying(RE::BIPED_OBJECT::kEditorCount); ++i) {
            const auto* equippedForm = biped->object[i].parent.object;
            if (equippedForm && equippedForm->formID == PIPBOY_ARMOR_FORM_ID) {
                _pipboyWorn = true;
                return true;
            }
        }
        return false;
    }

    /**
     * The armor worn in the head slot (slot 30 / biped index 0 = kHairTop, where hats/helmets always sit),
     * or nullptr if nothing armor-typed is worn there. Mirrors the biped-object read used by game::isInPowerArmor().
     */
    const RE::TESObjectARMO* RestrictionHandler::getWornHeadgear()
    {
        const auto player = game::getPlayer();
        if (!player) {
            return nullptr;
        }
        const auto biped = player->biped.get();
        if (!biped) {
            return nullptr;
        }
        const auto* equippedForm = biped->object[0].parent.object;
        if (!equippedForm || equippedForm->formType != RE::ENUM_FORM_ID::kARMO) {
            return nullptr;
        }
        return static_cast<const RE::TESObjectARMO*>(equippedForm);
    }

    /**
     * Immersive rule for a specific headgear: "light-capable". Deny list wins, then allow list, then the keyword
     * set (matched against the item's keywords). nullptr (nothing worn) -> not capable.
     */
    bool RestrictionHandler::isLightCapableHeadgear(const RE::TESObjectARMO* armor)
    {
        if (!armor) {
            return false;
        }
        const auto id = armor->formID;
        if (_headLightDenyIds.contains(id)) {
            return false;
        }
        if (_headLightAllowIds.contains(id)) {
            return true;
        }
        for (const auto keywordId : _headLightKeywordIds) {
            if (game::hasKeyword(armor, keywordId)) {
                return true;
            }
        }
        return false;
    }

    /**
     * Which part of the Immersive rule decides the headgear (see isLightCapableHeadgear()): "deny list", "allow list",
     * "keyword", or "no match" (not light-capable, or nothing worn).
     */
    const char* RestrictionHandler::getHeadgearRuleMatch(const RE::TESObjectARMO* armor)
    {
        if (!armor) {
            return "no match";
        }
        if (_headLightDenyIds.contains(armor->formID)) {
            return "deny list";
        }
        if (_headLightAllowIds.contains(armor->formID)) {
            return "allow list";
        }
        return isLightCapableHeadgear(armor) ? "keyword" : "no match";
    }

    /**
     * Immersive rule applied to the currently worn headgear.
     */
    bool RestrictionHandler::isLightCapableHeadgearWorn()
    {
        return isLightCapableHeadgear(getWornHeadgear());
    }

    /**
     * Whether the flashlight is currently allowed on the head. Power armor is always exempt (the PA helmet
     * lamp applies regardless). Out of PA the configured requirement decides: None always allows, AnyHeadGear
     * needs any slot-30 headgear, Immersive needs light-capable headgear.
     */
    bool RestrictionHandler::isHeadFlashlightAllowed()
    {
        if (game::isInPowerArmor()) {
            return true;
        }
        switch (g_config.flashlightHeadgearRequirement) {
        case FlashlightHeadgearRequirement::AnyHeadGear:
            return getWornHeadgear() != nullptr;
        case FlashlightHeadgearRequirement::Immersive:
            return isLightCapableHeadgearWorn();
        case FlashlightHeadgearRequirement::None:
        default:
            return true;
        }
    }

    /**
     * Is there is physically equipped weapon.
     */
    bool RestrictionHandler::isWeaponEquipped()
    {
        return _weaponHandler.isDrawn() || game::isUnarmedWeaponDrawn();
    }

    /**
     * Whether the flashlight may mount on the equipped weapon.
     * A drawn melee/unarmed weapon is disallowed.
     * If weapon-flashlight requirement is on the weapon must have found flashlight node.
     */
    bool RestrictionHandler::isWeaponFlashlightAllowed()
    {
        if (!_weaponHandler.isDrawn() || _weaponHandler.isMelee() || _weaponHandler.isUnarmed()) {
            return false;
        }
        return !isWeaponFlashlightMeshRequired() || _weaponFlashlightNode != nullptr;
    }

    /**
     * Whether the light may sit on the weapon as a location: a weapon (not bare fists) is drawn, and when the
     * weapon-flashlight requirement is on, isWeaponFlashlightAllowed(). With the requirement off a drawn melee weapon
     * carries it too, as the primary-hand config has always mounted it there.
     */
    bool RestrictionHandler::canWeaponCarryFlashlight()
    {
        return _weaponHandler.isDrawn() && (!isWeaponFlashlightMeshRequired() || isWeaponFlashlightAllowed());
    }

    /**
     * Per-frame driver (called from Flashlight::onFrameUpdate): refresh the weapon-flashlight detection cache,
     * then enforce the active restrictions. A weapon change re-resolves the light's location first: the location was
     * resolved earlier in the frame against the previous weapon, and a light on a weapon swapped for one without a
     * lamp must fall back rather than be turned off.
     */
    bool RestrictionHandler::onFrameUpdate()
    {
        F4CF_PERF_FUNCTION();
        const bool weaponChanged = checkWeaponChangeForFlashlightOnWeaponDetection();
        if (weaponChanged) {
            FlashlightState::refreshFlashlightLocation();
        }

        enforceRestrictions();

        return weaponChanged;
    }

    /**
     * Refresh the equipped-weapon tracking and the weapon-flashlight detection cache. Tracking (drawn weapon,
     * melee flag, power-armor state) is delegated to EquippedWeaponHandler and runs every frame regardless of
     * the requirement, because isWeaponEquipped() / isWeaponFlashlightAllowed() also answer "is a weapon in
     * the primary hand" for the location resolution, not just for the requirement. Only the recursive walk of
     * the weapon 3D for a flashlight mesh is gated by the requirement; it re-runs on a weapon change, caching
     * the found node (or nullptr when the weapon was holstered/unequipped). Returns whether the weapon changed.
     */
    bool RestrictionHandler::checkWeaponChangeForFlashlightOnWeaponDetection()
    {
        if (!_weaponHandler.detectChange()) {
            return false;
        }
        _weaponFlashlightNode = isWeaponFlashlightMeshRequired() && _weaponHandler.isDrawn() ? findWeaponFlashlightNode(game::getWeaponNode()) : nullptr;
        return true;
    }

    /**
     * Search the equipped weapon 3D for the first configured, visible flashlight mesh node (config order is
     * priority). Returns nullptr when the weapon node isn't visible or no configured node is present and
     * visible. The node names are user config (aWeaponFlashlightMeshNodes) — NIF names aren't contractual.
     */
    RE::NiAVObject* RestrictionHandler::findWeaponFlashlightNode(RE::NiAVObject* weaponNode)
    {
        F4CF_PERF_FUNCTION();
        if (!RE::NiNodeUtils::IsVisible(weaponNode)) {
            return nullptr;
        }
        for (const auto& nodeName : g_config.weaponFlashlightMeshNodes) {
            if (auto* node = RE::NiNodeUtils::FindObject(weaponNode, nodeName)) {
                logger::info("Found visible weapon-mounted flashlight node: {}", nodeName);
                return node;
            }
        }
        logger::debug("No visible weapon-mounted flashlight node found");
        return nullptr;
    }

    /**
     * Force the weapon-flashlight detection to re-scan on the next update() and drop the cached node. Called
     * on save load (the weapon 3D / node pointer is rebuilt, so a held pointer dangles) and on config reload
     * (the restriction may have been toggled on or the node list changed).
     */
    void RestrictionHandler::invalidate()
    {
        _weaponHandler.invalidate();
        _weaponFlashlightNode = nullptr;
        _pipboyWorn = false;
        resolveForms();
    }

    /**
     * Get the node that has the flashlight on the weapon only if it is configured to use it as the mount and
     * interaction point and it is found on the weapon.
     * The transform is a small offset hack to handle Tactical Weapons Mod and DOOMBASED mod together.
     */
    std::pair<RE::NiAVObject*, RE::NiTransform> RestrictionHandler::getOnWeaponFlashlightMeshNode()
    {
        RE::NiTransform transform{};
        const auto onWeaponMeshNode = g_config.weaponFlashlightMountBeamToMesh ? _weaponFlashlightNode : nullptr;
        if (onWeaponMeshNode) {
            transform = onWeaponMeshNode->local;
            transform.translate.y += -0.5f;
            if (RE::NiNodeUtils::IsVisible(onWeaponMeshNode)) {
                transform.translate.y += -4.0f;
            }
        }
        return { onWeaponMeshNode, transform };
    }

    /**
     * Enforce the active restrictions on the passive path. Skipped while a config-mode location override is
     * active so beam tuning isn't interrupted, a no-op while the light is off, and before the Pip-Boy is worn
     * (isFlashlightAvailable()), where the light is the vanilla wrist glow and stays under vanilla control.
     * The light turns off only when no location is available (see FlashlightState::resolveFlashlightLocation): with the
     * restriction fallback on, the headgear can't take it and both hands are on a weapon that can't carry it; with it
     * off, its own location is ruled out. Either way the player hears one sound. A light that loses its place while on
     * turns off with the vanilla off sound, and no message: the player just caused it. A light just turned on there
     * (the vanilla toggle: the gestures don't turn it on into nowhere) already played the on sound, so it goes off
     * silently and a message says why.
     */
    void RestrictionHandler::enforceRestrictions()
    {
        F4CF_PERF_FUNCTION();
        const bool lightOn = Utils::isFlashlightOn();
        const bool lightJustTurnedOn = lightOn && !_lightWasOn;
        _lightWasOn = lightOn;

        if (FlashlightState::isRuntimeLocationOverrideActive() || !lightOn || !isFlashlightAvailable() || FlashlightState::hasAvailableLocation()) {
            return;
        }

        logger::info("No location available for the flashlight (at {}) — turning it off", FlashlightState::getFlashlightLocationLabel(FlashlightState::flashlightLocation));
        Utils::turnFlashlightOff(!lightJustTurnedOn);
        f4cf::devbench::emit("restriction.lightOff",
            [] { return nlohmann::json{ { "location", FlashlightState::getFlashlightLocationLabel(FlashlightState::flashlightLocation) } }; });

        if (lightJustTurnedOn && common::isNowTimePassed(_lastNoLocationNotificationTime, 3000)) {
            game::showNotification(getNoLocationMessage());
            _lastNoLocationNotificationTime = common::nowMillis();
        }
    }

    /**
     * The HUD message for a light turned off with no location available, naming what ruled its place out. With the
     * restriction fallback on that is always both the head and the weapon. With it off, only the requested location
     * is tried, and of those only the head and the weapon can be ruled out (a requested hand is a free one).
     */
    const char* RestrictionHandler::getNoLocationMessage()
    {
        if (g_config.restrictionFallback) {
            return "Flashlight off: your headgear can't hold it, and the weapon in your hands has no flashlight.";
        }
        return FlashlightState::getRequestedFlashlightLocation() == FlashlightLocation::OnHead ? "Flashlight off: your headgear can't hold it."
                                                                                               : "Flashlight off: this weapon has no flashlight.";
    }

    /**
     * Dump every head-slot (CK slot 30) armor, split into the Immersive rule's allowed (light-capable) and
     * blocked sets. Reuses DebugInventory's print-all walk with isLightCapableHeadgear() as the filter
     * predicate, so the listing reflects the resolved keyword/allow/deny lists exactly. A tuning aid for the
     * Immersive lists — it always uses the Immersive rule regardless of the active requirement mode or PA.
     */
    void RestrictionHandler::dumpHeadgear()
    {
        using game::DebugInventory;

        DebugInventory::ItemFilter filter;
        filter.slotMask = 1u << 0; // CK biped slot 30 — where hats / helmets sit (see getWornHeadgear)

        logger::info("==== Immersive rule: allowed (light-capable) headgear ====");
        filter.predicate = [](const RE::TESForm* form) { return isLightCapableHeadgear(static_cast<const RE::TESObjectARMO*>(form)); };
        DebugInventory::iterateObjects(DebugInventory::Operation::Print, DebugInventory::ItemCategory::Armor, filter);

        logger::info("==== Immersive rule: blocked headgear ====");
        filter.predicate = [](const RE::TESForm* form) { return !isLightCapableHeadgear(static_cast<const RE::TESObjectARMO*>(form)); };
        DebugInventory::iterateObjects(DebugInventory::Operation::Print, DebugInventory::ItemCategory::Armor, filter);
    }
}
