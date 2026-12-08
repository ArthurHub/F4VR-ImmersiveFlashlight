#pragma once

#include "BodyFlashlightMesh.h"
#include "FlashlightMesh.h"
#include "OnWeaponBeamMesh.h"
#include "vr/game/WandActivationSphere.h"

namespace ImFl
{
    /**
     * Drives the VR flashlight: per-frame location tracking, on/off detection, the power-armor transition
     * fix, the stowed body model, and the three proximity gestures that move the light between locations.
     * The light is either off or on at one location — head (OnHead / OnPAHead), offhand, primary hand, or
     * weapon (the primary-hand location resolved with a drawn regular weapon). Each gesture suppresses its
     * bound button (with a one-shot entry haptic) only while it is actually actionable in the current state.
     *
     * Available transitions:
     *
     * - Body grab (offhand / primary-hand button at the belt stow): grabs the light into that hand — on
     *   from off, or moved there from the head (and, for the offhand only, from the weapon). Firing it again
     *   while the light is already held in that hand returns it (off). The primary hand can neither grab nor
     *   return while it holds a drawn weapon. Hand-to-hand moves are not done here — use the primary-hand
     *   gesture.
     *
     * - Head activation (offhand wand near the HMD): a tap puts the light on the head — on from off, switched
     *   there from a hand/weapon, or off when already head-mounted. A long-press pulls a head-mounted light to
     *   the offhand.
     *
     * - Primary-hand activation (offhand wand near the primary-hand wand): a tap moves/toggles the on light
     *   among the offhand, primary hand, and weapon — offhand -> primary hand (empty) or -> weapon (regular
     *   weapon drawn), primary hand -> offhand, head -> weapon (regular weapon drawn), weapon -> off. From off
     *   it turns the light on only at the weapon (regular weapon drawn, regardless of stored location) — never
     *   into an empty hand. A melee/unarmed weapon is inert. A long-press pulls an on-weapon light back to the
     *   offhand.
     *
     * - Two-handed weapon toggle (zone-less offhand binding): while the offhand grips the weapon two-handed
     *   (so it can't reach the primary-hand sphere) and the light is / would be on the weapon, a press of the
     *   bound offhand button toggles the weapon light on/off from anywhere. Defers to the proximity gestures
     *   when the offhand is inside one of their zones (so a shared button isn't handled twice).
     *
     * All gestures are inert while a gesture-blocking game menu is open (workbench, container, dialogue,
     * terminal, ... — see Utils::findOpenGestureBlockingMenu(); the Pip-Boy is not one), so their buttons reach the menu.
     *
     * Outside the gestures, entering/exiting power armor re-resolves the location (and restores a recently-on
     * light), and the in-game config UI can set the location directly.
     */
    class Flashlight
    {
    public:
        /**
         * A gesture and the binding of it that fires, for simulateGesture().
         */
        enum class SimulatedGesture : std::uint8_t
        {
            BodyGrabOffhand,
            BodyGrabPrimaryHand,
            HeadTap,
            HeadLongPress,
            PrimaryHandTap,
            PrimaryHandLongPress,
            WeaponToggle,
        };

        /**
         * A gesture's two bindings as fed to its sphere this frame, each DisabledBinding in states where it doesn't act.
         */
        struct GestureBindings
        {
            input::InputBinding primary;
            input::InputBinding secondary;
        };

        /**
         * A proximity gesture's zone as its sphere tests it this frame: the node it is placed against (null while
         * there is none), the zone in that node's space, whether it is live, and the bindings fed to it.
         */
        struct GestureZone
        {
            const char* name;
            const game::WandActivationSphere* sphere;
            RE::NiNode* node;
            RE::NiTransform zone;
            bool enabled;
            GestureBindings bindings;
        };

        explicit Flashlight();

        void onFrameUpdate();
        void onGameSessionLoaded();
        const char* simulateGesture(SimulatedGesture gesture);
        std::array<GestureZone, 3> getGestureZones() const;

    private:
        static void applyConfigChange();
        void handlePowerArmorTransition();
        bool isBodyStowEnabled() const;
        void updateBodyStow();
        bool checkBodyGrab();
        GestureZone getBodyGrabZone() const;
        GestureZone getHeadZone() const;
        GestureZone getPrimaryHandZone() const;
        static GestureBindings getBodyGrabBindings();
        static GestureBindings getHeadBindings();
        static GestureBindings getPrimaryHandBindings();
        bool isWeaponToggleActive() const;
        void checkHeadActivation();
        void checkPrimaryHandActivation();
        void checkWeaponFlashlightToggle();
        void updateWeaponToggleSuppression(bool active);
        void alignWandMovementToBeam() const;
        static void bodyGrab(input::Hand hand);
        static void headTap(input::Hand hand);
        static void headToHand(input::Hand hand);
        static void primaryHandTap(input::Hand hand);
        static void weaponToOffhand(input::Hand hand);
        static void weaponToggle(input::Hand hand);
        static void adjustFlashlightTransformToHandOrHead(const RE::NiAVObject* inHandLightAnchor);
        static void onWeaponTransformFinalized();
        void maybeShowFPSStabilizerModWarning();

        bool _wasInPowerArmor = false;
        // A gesture-blocking game menu is open this frame (Utils::findOpenGestureBlockingMenu()): every gesture is inert.
        bool _gesturesBlockedByMenu = false;
        // The Pip-Boy isn't worn yet this frame (RestrictionHandler::isFlashlightAvailable()): no flashlight — every gesture is inert and the body model is hidden.
        bool _flashlightUnavailable = false;
        // The two-handed toggle's binding as suppressed now (updateWeaponToggleSuppression()), empty when nothing is.
        std::optional<input::InputBinding> _weaponToggleSuppressed;
        // The suppressor owner of the two-handed toggle's button.
        static constexpr std::string_view WEAPON_TOGGLE_SUPPRESSOR_KEY = "ImFl_WeaponToggle";
        int _flashlightOnRecentlyFrames = 0;
        uint64_t _lastVRFPSStabilizerWarningTime = 0;

        FlashlightMesh _inHandFlashlightMesh;
        OnWeaponBeamMesh _onWeaponBeamMesh;
        BodyFlashlightMesh _bodyFlashlightMesh;
        game::WandActivationSphere _bodyGrabSphere;
        game::WandActivationSphere _headSphere;
        game::WandActivationSphere _primaryHandSphere;
    };
}
