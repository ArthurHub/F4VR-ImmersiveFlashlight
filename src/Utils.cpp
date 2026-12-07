#include "Utils.h"

#include <algorithm>
#include <format>

#include "Config.h"
#include "core/common/CommonUtils.h"
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"

namespace ImFl
{
    /**
     * Get a readable label for a VR controller hand enum.
     */
    const char* Utils::getHandLabel(const input::Hand hand)
    {
        switch (hand) {
        case input::Hand::Left:
            return "Left";
        case input::Hand::Right:
            return "Right";
        case input::Hand::Primary:
            return "Primary";
        case input::Hand::Offhand:
            return "Offhand";
        default:
            return "Unknown";
        }
    }

    /**
     * Check if the "VR FPS Stabilizer - Fallout" mod is loaded to warn the user about the incompatibility.
     */
    bool Utils::isVRFPSStabilizerModInstalled()
    {
        if (common::isDLLModLoaded("VRFPSStabilizerFallout")) {
            logger::info("Detected incompatible 'VR FPS Stabilizer - Fallout' mod");
            return true;
        }
        return false;
    }

    /**
     * Whether the given content plugin (.esp/.esm) is present in the current load order. Matched by filename
     * load-order-independently via TESDataHandler, so it works regardless of the plugin's index.
     */
    bool Utils::isPluginLoaded(const std::string_view pluginName)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        return dataHandler && dataHandler->LookupLoadedModByName(pluginName) != nullptr;
    }

    /**
     * Load the gobo texture into the game so it will be available to the flashlight light, and return it.
     * The game caches the texture so when the path is set on "textureName" it can find it.
     * Only load each texture once; the reference taken here keeps it loaded.
     * The load reads the DDS from disk on the calling thread (~11 ms for a 1024x1024 gobo, a whole VR frame), so the
     * configured gobos are loaded ahead of use by loadConfiguredGoboTextures().
     */
    RE::NiTexture* Utils::loadGoboTexture(const std::string& goboFilePath)
    {
        auto key = getGoboCacheKey(goboFilePath);
        if (const auto it = _goboTextures.find(key); it != _goboTextures.end()) {
            return it->second.get();
        }
        F4CF_PERF_SCOPE("load");

        logger::info("Loading gobo texture: {}", goboFilePath);
        RE::NiPointer<RE::NiTexture> newGoboTexture;
        RE::BSShaderManager::GetTexture(goboFilePath.c_str(), true, newGoboTexture, false, false, false);
        const auto texture = newGoboTexture.get();
        _goboTextures.emplace(std::move(key), std::move(newGoboTexture));
        return texture;
    }

    /**
     * Load the gobo of every flashlight location at game load, so a location change never loads one mid-game.
     */
    void Utils::loadConfiguredGoboTextures()
    {
        for (const auto* path :
            { &g_config.flashlightOnHeadGoboPath, &g_config.flashlightOnPAHeadGoboPath, &g_config.flashlightInHandGoboPath, &g_config.flashlightOnWeaponGoboPath }) {
            if (!path->empty()) {
                loadGoboTexture(*path);
            }
        }
    }

    /**
     * The gobo cache key: the path lower-cased, with forward slashes as backslashes. The config spells a path as written
     * ("data\Textures\..."), while the light form hands the same one back upper-cased ("DATA\TEXTURES\...").
     */
    std::string Utils::getGoboCacheKey(const std::string_view goboFilePath)
    {
        std::string key(goboFilePath);
        std::ranges::transform(key, key.begin(), [](const unsigned char c) { return c == '/' ? '\\' : static_cast<char>(std::tolower(c)); });
        return key;
    }

    /**
     * Is Flashlight on.
     */
    bool Utils::isFlashlightOn()
    {
        return game::getPlayer()->IsPipboyLightOn();
    }

    /**
     * Turns flashlight on if it's off.
     */
    void Utils::turnFlashlightOn()
    {
        const auto player = game::getPlayer();
        if (!player->IsPipboyLightOn()) {
            player->TogglePipBoyLight(false);
        }
    }

    /**
     * Turns flashlight off if it's on. Without sound it calls the toggle's worker, ShowPipboyLight(false), directly:
     * the same off (IsPipboyLightOn reads the light pointer it clears, and the lamp's glow meshes flip), minus the
     * toggle's UIPipBoyLightOff menu sound and gamepad light-bar update.
     */
    void Utils::turnFlashlightOff(const bool withSound)
    {
        const auto player = game::getPlayer();
        if (!player->IsPipboyLightOn()) {
            return;
        }
        if (withSound) {
            player->TogglePipBoyLight(false);
        } else {
            player->ShowPipboyLight(false, false);
        }
    }

    /**
     * Check if flashlight shadows are currently enabled in config.
     */
    bool Utils::areFlashlightShadowsEnabled()
    {
        return g_config.flashlightFlagsBitmask != FLASHLIGHT_FLAGS_NO_SHADOWS;
    }

    /**
     * Enable or disable the vanilla game's global flashlight (Pipboy light) toggle by pushing the
     * "fPipboyLightDelay:Controls" game setting.
     */
    void Utils::updateVanillaFlashlightToggleDisabled()
    {
        if (_originalPipboyLightDelay <= 0) {
            const auto setting = game::getIniSetting("fPipboyLightDelay:Controls", true);
            if (!setting) {
                return;
            }
            _originalPipboyLightDelay = setting->GetFloat();
        }

        if (_vanillaFlashlightToggleDisabled == g_config.disableVanillaFlashlightToggle) {
            return;
        }
        const auto setting = game::getIniSetting("fPipboyLightDelay:Controls", true);
        if (g_config.disableVanillaFlashlightToggle) {
            logger::info("Disable vanilla flashlight toggle");
            setting->SetFloat(99);
        } else {
            logger::info("Restore vanilla flashlight toggle ({})", _originalPipboyLightDelay);
            setting->SetFloat(_originalPipboyLightDelay);
        }
        _vanillaFlashlightToggleDisabled = g_config.disableVanillaFlashlightToggle;
    }

    /**
     * Keep the flashlight on while the Pip-Boy is open, or restore the vanilla behavior of turning it off, by patching
     * the IsPipboyLightOn call in PipboyManager::InitPipboy to report the light off (see
     * RE::VRHookSites::InitPipboyIsPipboyLightOn): the game then neither hides the light as the Pip-Boy opens
     * nor shows it again as it closes. Writes code, so runs on the game thread. The call site's bytes are checked
     * first, leaving a different game build or another mod's patch of the same spot alone.
     */
    void Utils::updateKeepFlashlightOnInPipboy()
    {
        const bool keepOn = g_config.keepFlashlightOnInPipboy;
        if (_keepFlashlightOnInPipboyApplied == keepOn) {
            return;
        }
        _keepFlashlightOnInPipboyApplied = keepOn;

        // call PlayerCharacter::IsPipboyLightOn / xor eax, eax + nop padding
        static constexpr std::array<std::uint8_t, 5> CALL_IS_PIPBOY_LIGHT_ON{ 0xE8, 0xDA, 0x2C, 0x2F, 0x00 };
        static constexpr std::array<std::uint8_t, 5> LIGHT_OFF{ 0x31, 0xC0, 0x90, 0x90, 0x90 };
        const auto& expected = keepOn ? CALL_IS_PIPBOY_LIGHT_ON : LIGHT_OFF;
        const auto& replacement = keepOn ? LIGHT_OFF : CALL_IS_PIPBOY_LIGHT_ON;

        const auto address = RE::VRHookSites::InitPipboyIsPipboyLightOn.address();
        if (std::memcmp(reinterpret_cast<const void*>(address), expected.data(), expected.size()) != 0) {
            logger::warn("Unexpected code where the Pip-Boy turns the flashlight off (another mod patched it?), not changing it");
            return;
        }
        REL::safe_write(address, replacement.data(), replacement.size());
        logger::info("{}", keepOn ? "Keep the flashlight on while the Pip-Boy is open" : "Restore vanilla: the flashlight turns off while the Pip-Boy is open");
    }

    /**
     * The name of the first open menu that blocks the flashlight gestures, or null when none does. A menu blocks
     * when it is in GESTURE_BLOCKING_MENUS, or carries any GESTURE_BLOCKING_MENU_FLAGS and isn't in
     * GESTURE_ALLOWED_MENUS — so menus added by other mods block too, without being named. The always-open HUD
     * menus carry none of those flags.
     * A change of the blocking menu is logged at info. Every change to the set of open menus (or their blocking
     * flags) is logged at debug with each menu's flags, since the flag rule is the part that could misjudge a VR
     * menu. The returned name lives in the game's string pool.
     */
    const char* Utils::findOpenGestureBlockingMenu()
    {
        F4CF_PERF_FUNCTION();
        const auto ui = RE::UI::GetSingleton();
        if (!ui) {
            return nullptr;
        }

        const auto matchesAny = [](const char* name, const auto& names) {
            return std::ranges::any_of(names, [name](const char* candidate) { return _stricmp(name, candidate) == 0; });
        };

        RE::BSAutoReadLock lock{ RE::UI::GetMenuMapRWLock() };
        const auto forEachOpenMenu = [ui](const auto& visit) {
            for (const auto& [menuName, entry] : ui->menuMap) {
                if (entry.menu && entry.menu->OnStack() && menuName.c_str()) {
                    visit(menuName.c_str(), entry.menu->menuFlags.underlying());
                }
            }
        };

        const char* blockingMenu = nullptr;
        std::size_t signature = 0;
        forEachOpenMenu([&](const char* name, const std::uint32_t flags) {
            const auto blockingFlags = flags & GESTURE_BLOCKING_MENU_FLAGS;
            signature ^= std::hash<std::string_view>{}(name) * 31 + blockingFlags;
            if (!blockingMenu && (matchesAny(name, GESTURE_BLOCKING_MENUS) || (blockingFlags != 0 && !matchesAny(name, GESTURE_ALLOWED_MENUS)))) {
                blockingMenu = name;
            }
        });

        const std::string_view blockingMenuName = blockingMenu ? blockingMenu : "";
        if (blockingMenuName != _gestureBlockingMenu) {
            _gestureBlockingMenu = blockingMenuName;
            logger::info("Gestures {}", blockingMenu ? std::format("blocked by: {}", blockingMenu) : "unblocked");
        }

        if (signature != _openMenusSignature) {
            _openMenusSignature = signature;
            if (logger::isDebugEnabled()) {
                std::string openMenus;
                forEachOpenMenu([&](const char* name, const std::uint32_t flags) { openMenus += std::format(" {}[0x{:X}]", name, flags); });
                logger::debug("Open menus changed (gestures blocked by: {}):{}", blockingMenu ? blockingMenu : "none", openMenus);
            }
        }
        return blockingMenu;
    }

    /**
     * The menu findOpenGestureBlockingMenu() last found blocking the gestures; empty when none.
     */
    const std::string& Utils::getGestureBlockingMenu()
    {
        return _gestureBlockingMenu;
    }
}
