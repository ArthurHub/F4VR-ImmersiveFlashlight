# CLAUDE.md

Guidance for Claude Code in this repository.

## Project

A C++23 F4SE plugin for Fallout 4 VR that replaces the Pip-Boy flashlight. The light mounts on the head, the power-armor head, either hand or the weapon, and each mount has its own beam (intensity, radius, FOV, color, gobo).

- **Gestures:** a flashlight model stowed on the belt is grabbed into a hand and put back to turn it off. The offhand near the HMD puts it on the head. The offhand near the primary hand moves it between the hands and onto the weapon.
- **Optional gates:** the head light can require headgear, and the weapon light a modeled lamp on the weapon.
- **NPCs** notice the beam.
- **Config:** Mods Config FO4 VR edits the settings. Its Beam page opens an in-world beam tuning screen.

Feature behavior and its traps: [docs/tech/architecture.md](docs/tech/architecture.md). Build setup, auto-copy, packaging, logs and debugging: [docs/development.md](docs/development.md).

## Build

```bash
cmake --preset default          # VS 2026 (inherit the hidden vs2022 preset for VS 2022)
cmake --build --preset release  # or debug; tracy = Release + Tracy zones
cmake --build --preset package  # versioned .7z of the DLL + data/mod in build/package
```

- Needs `VCPKG_ROOT`, MSVC x64, and `git submodule update --init --recursive`.
- The vcpkg baseline follows the framework's, as CommonLibF4 is built against it. Change it only together with the framework.
- Unit tests (Catch2, no game): `ctest --test-dir build -C Release --output-on-failure` after a build; CI runs them. [tests/CMakeLists.txt](tests/CMakeLists.txt) builds them of the framework's test pieces (`external/FO4-CommonFramework/docs/mod-tests.md`). The plain-std ones test the location and grip rules, the shadow-distance rule and the NPC-detection math; the linked ones the mod's texts, and its config: the shipped TOML's values, the update from the INI, and the Mods Config spec against the TOML.
- The rest of the testing is in game. Before a release, run `pytest tests/e2e` with the game at the main menu or in QASmoke. It drives the mod through devbench. See [tests/e2e/README.md](tests/e2e/README.md).

## Code style

- clang-format (`.clang-format`, 180 columns, CRLF), run through pre-commit.
- All code is in `namespace ImFl`; the FRIK client is `frik::api`.
- camelCase functions and variables, PascalCase types.
- Logging through `logger::trace/debug/info/warn/error`.
- [src/PCH.h](src/PCH.h) is the precompiled header.

## Architecture

[src/FlashlightMod.cpp](src/FlashlightMod.cpp) is the `ModBase` subclass:

- `onModLoaded()` sets up devbench, blocks FRIK's flashlight and registers the Mods Config client.
- `onGameLoaded()` patches the mining-helmet keyword, initializes `RestrictionHandler` / `WeaponGripHandler`, creates `Flashlight` and `BeamScreen`, and initializes the FRIK API.
- `onFrameUpdate()` drives `Flashlight`, then `ShadowDistance`, then `BeamScreen`.

| Component | Responsibility |
| --- | --- |
| [Flashlight](src/Flashlight.cpp) | Per-frame driver: light placement, on/off, PA transitions, the three activation spheres and the gestures, the zone-less two-handed weapon toggle. Owns the mesh helpers. |
| [FlashlightState](src/FlashlightState.cpp) | Static runtime state: the location, grip style and active beam values. Location switching and `refreshLightValues(mode)`. |
| [FlashlightGripRules](src/FlashlightGripRules.cpp) | Plain std, unit tested: the controller's tilt and the Forward / Overhand grip it gives, with its hysteresis. |
| [FlashlightLocationRules](src/FlashlightLocationRules.cpp) | Plain std, unit tested: the location a config asks for, which are available, and the fallback order, over `LocationFacts` the game answers on demand. |
| [Utils](src/Utils.cpp) | Raw light on/off, gobo cache, menu gating, the vanilla-toggle disable and the keep-on-in-Pip-Boy patch. |
| [LiveLight](src/LiveLight.cpp) | Refreshes the live engine light in place, or re-creates it. See [pipboy-light-internals.md](docs/tech/pipboy-light-internals.md). |
| [FlashlightMesh](src/FlashlightMesh.cpp) / [BodyFlashlightMesh](src/BodyFlashlightMesh.cpp) / [OnWeaponBeamMesh](src/OnWeaponBeamMesh.cpp) / [BeamGlowMesh](src/BeamGlowMesh.cpp) | Node lifecycles: the in-hand model (roots the light at its lens), the stowed belt model, the glow at the weapon's lamp, and the visible beam cone. |
| [RestrictionHandler](src/RestrictionHandler.cpp) | The headgear and weapon-lamp gates, Pip-Boy availability, and `enforceRestrictions()` turning the light off. |
| [WeaponGripHandler](src/WeaponGripHandler.cpp) | Which hand holds the weapon (FRIK / ROCK), ROCK's post-solve callback and trigger remap. |
| [RockBridge](src/api/RockBridge.cpp) | The only code that includes ROCK's API: connection and per-physical-hand facts in the mod's own types. ROCK 1.0+ only: its headers in [src/api/ROCK/](src/api/ROCK/) are copied as-is from ROCK's `include/ROCK/` at a release tag. |
| [ShadowDistance](src/ShadowDistance.cpp) / [ShadowDistanceRules](src/ShadowDistanceRules.cpp) | Extends the renderer's shadow distance (`RE::VRShadowSystem`) to the active beam's radius every frame while the light is on with shadows, and restores the game's value after; the rule is plain std and unit tested. |
| [NpcDetectionMath](src/NpcDetectionMath.cpp) | Plain std, unit tested: the beam's strength at a distance, the sound and light levels it gives, and the light level's hold and fade. |
| [NpcDetectionHandler](src/NpcDetectionHandler.cpp) | NPCs react to the beam. See [npc-light-detection.md](docs/tech/npc-light-detection.md). |
| [BeamScreen](src/config-mode/BeamScreen.cpp) | In-world beam tuning per location, built from framework `vrui` panels. Hands its edits to Mods Config. |
| [Config](src/Config.cpp) | Typed TOML values, per-location beam settings, hot-reload. |
| [ModTexts](src/ModTexts.cpp) | Loads the mod's texts from `Interface\Translations` into the framework's `common::Texts`; `notify(key, args...)` shows a HUD message by key. |
| [devbench](src/devbench/) | The mod's state, events and actions of the `immersiveflashlightvr` devbench tool. |

The framework (`external/FO4-CommonFramework`) provides `WandActivationSphere`, `vrui`, input bindings, config, Mods Config previews, devbench, perf, and the physics ray cast NPC detection's line of sight uses (`core/game/RayCast.h`). Each has a README under `external/FO4-CommonFramework/src/core/<area>/`, or `src/vr/<area>/` for the VR-only ones (`vrui`, input).

## Rules

- **Light state** changes only through `Utils::` (on/off) and `FlashlightState::` (location, beam values). A gesture that turns the light on into a new location switches the location first, so the light comes on with that location's values.
- **Scene graph:** attach nothing under the player's 3D, which character creation rebuilds (a node of ours in it crashes the game). Hang a node under the VR primary-hand UI attach node and place it each frame.
- **Game thread:** engine calls and light refreshes run there. A config reload, even one from the file watcher's thread, is applied in `Flashlight::onFrameUpdate()` (`consumeValuesReloaded()`).
- **vrui handlers** fire mid-`UIManager` iteration: set a flag and attach or detach in the next frame update.
- **Handedness:** zones and transforms are authored right-handed, and the caller mirrors them (Z) for a left-handed player.
- **Texts:** a text the player reads is a key of [data/strings/ImmersiveFlashlightVR_en.txt](data/strings/ImmersiveFlashlightVR_en.txt), never a literal: `common::text(key)` / `common::formatText(key, args...)`, or `notify(key, args...)` for a HUD message. `\n` in a text is a line break. The DLL embeds no texts: the build writes the file into the game as `Interface\Translations\ImmersiveFlashlightVR_en.txt` (`f4cf_copy_to_game`'s `STRINGS`, and `f4cf_write_strings` in the packaging), and the mod and Mods Config read it there. Logs, devbench and debug draw stay in English. Translating: [docs/translating.md](docs/translating.md).
- **Shipped translations:** [data/strings/](data/strings/) has a file per language beside the English (`ImmersiveFlashlightVR_<language>.txt`, UTF-8, translated by machine), which the build writes into the game with it, in the English file's order, with the framework's `f4cf.` keys at the end as Mods Config's own files word them. A key added to, changed in or removed from the English is changed in every one of them in the same change. The unit tests ([tests/linked/TextsTests.cpp](tests/linked/TextsTests.cpp), the framework's `F4CF::test_texts`) check each has every key, with the English text's `{}` values and tags, and that the keys the code and the config spec show are the English's, each shown.

## Config

- [data/config/ImmersiveFlashlightVR.toml](data/config/ImmersiveFlashlightVR.toml) ships embedded in the DLL and is hot-reloaded while the game runs.
- `[ImmersiveFlashlightVR]` holds the common settings. Each advanced feature has its own `[ImFl_*]` section, and `[Debug]` the logging.
- Key prefixes give the type: `b` `i` `f` `s`, `t` transform, `c` color, `k` binding, `h` hand pose, `a` list.
- A key's section is the `SECTION_*` constant (or `DEFAULT_SECTION`) it is read with in `Config::loadConfigInternal()`. A moved key needs the same section where it is written.
- Bumping `iVersion` rewrites a user's file into the shipped layout, keeping values that match by section and key. A moved key resets to its default.
- [data/mod/ModsConfigFO4/Config/ImmersiveFlashlightVR/spec.json](data/mod/ModsConfigFO4/Config/ImmersiveFlashlightVR/spec.json) is the Mods Config spec. A setting's id is `<key>:<section>`, and its `default` must match the TOML's, which the unit tests check. A key added, renamed or moved in the TOML needs the same change here.
- Every text of the spec but `displayName` is a `$config.*` token of the strings file, which Mods Config reads from `Interface\Translations\ImmersiveFlashlightVR_en.txt` on disk: the release and the dev build's copy write it. A short label several rows share is one `config.label.*` key. Pre-commit's `config-spec-check` runs [cmake/check-config-spec.cmake](cmake/check-config-spec.cmake), which stages that file and reports a token it lacks.

## Reference

The F4VR modding reference library is at `C:\Stuff\GitHub\Mine\Modding-Reference\F4VR`. Its `CLAUDE.md` indexes it. Consult it for FO4-CommonLib types, VR addresses, PlayerNodes offsets and hand-attachment techniques.
