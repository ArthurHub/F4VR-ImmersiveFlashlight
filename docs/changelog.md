## v1.4.3

- Shadows: The beam is no longer cut off at the game's shadow distance (`fShadowDistance`, 3000 at lower settings) when its distance is set farther. While the light is on with shadows, the game's shadow distance is raised to the beam's, and set back when it turns off; it also holds against Shadow Boost, which resets it every frame. Other lights cast shadows that far too while the light is on. **Shadows reach the beam's end** (General page) turns it off.
- Beam: The distance goes up to 12000 (was 10000), in Mods Config and in the beam tuning panel.
- Translations: The mod's page in Mods Config, the beam tuning panel and the HUD messages can be translated, with one file, `Interface\Translations\ImmersiveFlashlightVR_<language>.txt`. They show in the language of Mods Config's menu. The mod ships German, French, Spanish, Italian, Polish, Brazilian Portuguese, Russian, Japanese, Korean and Simplified and Traditional Chinese, translated by machine, and the English file to start a new one from: see [Translating](translating.md).
- Fixed the two-handed weapon light toggle (offhand trigger) also opening the Pip-Boy when it isn't on the wrist (in front or projected), which hid the weapon. An existing config keeps its old binding: add `suppress = true` to `kToggleWeaponFlashlightTwoHandedBinding` in `[ImFl_WeaponMount]`.

## v1.4.2

- ROCK: Updated to ROCK 1.0's API. ROCK 1.0 refuses mods built for its old API and closes the game, so ROCK 0.9x is no longer supported. With a weapon in each hand, the light stays out of the hand holding the second weapon.
- ROCK: Firing from the left hand no longer moves the mod's primary-hand haptics to the offhand (fixed in ROCK 1.0).

## v1.4.1

- Config: A gesture zone's sphere shows in the world while you point at its settings in Mods Config, so you see which zone they set. A zone's row shows it only while that zone is the one in use, in power armor or not. Needs Mods Config FO4 VR 0.11 or later.
- Dev: The devbench tool's `powerArmor` action is gone. devbench's own `player` tool finds the frames and gets the player in and out.

## v1.4

- Config: Every setting is now edited in game in [Mods Config FO4 VR](https://www.nexusmods.com/games/fallout4/mods/110945), applied live, with Save and Discard. It replaces the main and misc config screens and the FRIK config button.
- Config: The beam tuning panel opens from the Beam page in Mods Config. Its changes become pending edits there, saved or discarded with the rest, and its Save button is gone. Each tuned value shows the thumbstick push that tunes it at the end of its row.
- Config: The config file is now `ImmersiveFlashlightVR.toml`. Your INI settings are carried over on first load.
- Restrictions: A light whose place a restriction rules out now moves to the next free place (your head, a free hand, then the weapon) instead of turning off, and returns once its place is allowed again. Taking off your helmet moves a head light to your offhand. With no place left (no eligible headgear and both hands on a gun without a lamp), it turns off, and turning it on there shows a message saying why instead of only playing the toggle sound. **Move the light when its place isn't allowed** (General page) turns the move off, so the light turns off instead.
- Flashlight: The light moves silently when it switches place on its own (a grip, a drawn weapon, a restriction). Moving it with a gesture still plays the light-on sound.
- Flashlight: With movement by controller direction, holding the light in your offhand with the controller pointing backward (as an overhand grip can) no longer reverses your movement: the stick is flipped so you move where the beam points. **Fix reversed movement** (Advanced page, grip settings) turns it off.
- Fixed the weapon light staying off after switching to a gun without a lamp (with the weapon-flashlight requirement on). Toggling the light only played its sound.
- Dev: The devbench tool's `gesture` action fires any gesture as if its button were pressed in its zone, with the same rules for when it acts, so a script can test the gestures. Its `powerArmor` action finds the nearest power armor frame for a test to get into.

## v1.3.1

- Dev: Added a devbench `immersiveflashlightvr` tool. Its `state` reports the light (location, beam), what gates the gestures, weapon grips, restrictions, the last NPC detection event and whether the config UI is open. Its actions turn the light on/off or move it, open or close the config UI, and explain the headgear and weapon restrictions. It publishes events for fired gestures, restriction turn-offs, and every state change. Session config overrides (`set` / `clear`) now apply to the light like an INI edit does.

## v1.3

- Flashlight: The hand-held flashlight and a weapon's lamp now show a glow cone that matches the beam's spread, color, and brightness, and follows the beam live as you tune it. Its brightness and width are adjustable in the INI.
- ROCK: Updated to ROCK's modular API. ROCK 0.9 dropped the old API, so the mod had stopped detecting ROCK's weapon grips. Older ROCK versions without the modular API are no longer supported.
- Fixed the in-hand beam not lining up with the flashlight model. The light now comes out of the model's lens.
- Fixed the primary-hand gesture zone reacting to the offhand on a two-handed weapon's foregrip, where it showed its icon and a long-press pulled the light off the weapon. The two-handed toggle handles the light there.
- Fixed a brief stutter the first time a gesture icon or the config UI is shown.

## v1.2

- Pip-Boy: The flashlight now stays on while the Pip-Boy is open, as it already did in power armor. It can be turned off in the INI for the vanilla behavior.
- Config: Redesigned the in-game config UI. The main menu lists the controller button each gesture uses, and the beam tuning screen shows the thumbsticks that tune it.
- Config: The gobo and color buttons show the current gobo texture and beam color with the preset's name, and beam tuning shows the three tuned values on screen, highlighting the one you just changed.
- Config: Beam tuning updates the lit flashlight live instead of flicking it off and on, and each tuning step ticks the controller. INI changes apply to a lit flashlight without the toggle sounds.
- Gestures: The chest grab zone and the primary-hand zone show a small flashlight icon while your hand is inside, replacing the chest's sphere. Each gesture's icon and sphere look (style preset, color, glow, size) is configurable in the INI.

## v1.1.1

Fixed the mod failing to connect to newer FRIK versions that extend the FRIK API resulting in no flashlight in hand.

## v1.1

- ROCK: Added support for [ROCK](https://github.com/brunocatani/ROCK) weapon handling alongside FRIK. A two-handed grip from either mod puts the light on the weapon.
- ROCK: The free primary hand can hold the light while the offhand handles the weapon on its own.
- Fixed a crash when starting a new game or loading a save under certain conditions.
- Fixed flashlight gestures working while some game menus were open (workbench, container, etc.).
- Fixed flashlight gestures working before the Pip-Boy is picked up. The light uses vanilla behavior until you get the Pip-Boy in Vault 111.

## v1.0

- Flashlight: Added a visible flashlight model held in your hand, with forward (thumb-up) and overhand (ice-pick) grips auto-detected from how you tilt the controller, or locked to one.
- Flashlight: Added a beam-less model stowed on your chest that you physically grab into your hand, and put back to turn the light off. The flashlight location is now tracked separately in and out of power armor.
- Gestures: Bring your offhand near your head to toggle the light as a cap lamp, or near your primary hand (or the flashlight on your gun) to move it to the hand or weapon; long-press either to pull the light back to your offhand.
- Gestures: Every gesture's binding, zone, haptics, and optional visible tuning sphere is configurable, and any gesture can be disabled.
- NPC Detection: NPCs now notice the flashlight beam, which vanilla ignores entirely for stealth. Carrying a lit flashlight makes you somewhat visible, putting the beam on someone makes you much more so, and a bright beam in a hostile's face at close range means they've seen you.
- Restrictions: Added an optional headgear requirement that gates the head-mounted light behind worn headgear, either any headgear or only light-capable helmets.
- Restrictions: Added an optional weapon-flashlight requirement that gates the weapon-mounted light behind a weapon carrying a modeled flashlight, rooting the beam and its glow at that lamp. Auto-detects supported weapon mods such as Tactical Weapon Mods.
- Config: Split the in-game UI into a main menu plus beam and misc screens, with buttons to open the INI or the online docs. The on-weapon beam can now be tuned without a weapon in hand.
- Config: Added an option to disable the vanilla flashlight toggle so only the mod's gestures control the light, and reorganized the INI into a common section plus per-feature advanced sections.

## v0.9.1

- Power armor: Added separate configuration for the power-armor helmet lamp.
- Power armor: Fixed the vanilla bug where the flashlight turned off when entering or exiting power armor.
- Power armor: Fixed a stale flashlight location when opening the config after entering or exiting power armor.
- Added a toggle for flashlight shadows.
- Added a warning when VR FPS Stabilizer is installed, as it can degrade flashlight shadows.

## v0.9

- Fixed the gobo textures being loaded from the wrong folder.
- Improved gobo texture loading with error handling and file-extension filtering.
- Documented how to disable shadows in the INI.

## v0.8

- Initial release.
- Flashlight in either hand, on the head, or mounted on a weapon, with automatic switching when a weapon is drawn.
- Independent beam settings per location: intensity, distance, spread, color, and gobo texture.
- In-game VR configuration UI, opened from the FRIK config menu and applied live.
- Gobo (beam pattern) texture support, loaded from a folder.
- INI changes are live-loaded into the running game.
