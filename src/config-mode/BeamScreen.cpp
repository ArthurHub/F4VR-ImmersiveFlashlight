#include "BeamScreen.h"

#include <ranges>

#include "Config.h"
#include "FlashlightState.h"
#include "ModTexts.h"
#include "Utils.h"
#include "api/FRIKApi.h"
#include "core/game/PlayerNodes.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "vr/input/VRControllersHaptic.h"
#include "vr/input/VRControllersManager.h"
#include "vr/input/VRControllersSuppressor.h"
#include "vr/vrui/BindingPrompt.h"
#include "vr/vrui/UIButtonPanel.h"
#include "vr/vrui/UIManager.h"
#include "vr/vrui/UITextPanel.h"
#include "vr/vrui/UIToggleButtonPanel.h"
#include "vr/vrui/UIToggleGroupContainer.h"

using namespace vrui;
using namespace common;

namespace
{
    const char* CONTROLLERS_SUPRESS_KEY = "ImFl_BeamConfig";

    // how long the value a thumbstick adjustment just changed stays highlighted in the values panel
    constexpr uint64_t TUNED_VALUE_HIGHLIGHT_MS = 1500;

    // wide enough for a value's name, the value and its prompt; wider than the two preset buttons it swaps
    // with, so the centred row shifts a little as tuning turns on
    constexpr float BEAM_VALUES_PANEL_WIDTH = 4.8f;

    // as tall as the buttons beside it, so the row stays even
    constexpr float BEAM_VALUES_PANEL_HEIGHT = 2.0f;

    // where a value starts, measured from the start of its row, so the three line up in a column
    constexpr float BEAM_VALUES_TAB_WIDTH = 2.4f;

    // tight: the prompt icons, taller than the text, are what keep the rows apart (UITextPanel::lineStep)
    constexpr float BEAM_VALUES_LINE_SPACING = 1.4f;

    // the thumbstick prompt ending each value's row, about as tall as a row's pitch
    constexpr BindingPromptStyle BEAM_VALUES_PROMPT_STYLE{ .imageHeight = 2.32f };

    // even padding top and bottom: the first and last rows' prompts reach past their text to the padding
    constexpr UIPanelStyle BEAM_VALUES_PANEL_STYLE = [] {
        auto style = F4CF_PANEL_STYLE;
        style.padding = { .top = 0.08f, .right = 0.3f, .bottom = 0.08f, .left = 0.3f };
        return style;
    }();

    /**
     * The thumbstick push of one hand along one axis, as the beam tuning reads it, for its prompt icon.
     */
    input::InputBinding tuningStick(const input::Hand hand, const input::Direction direction)
    {
        return input::InputBinding{ .hand = hand, .type = input::ActivationType::AxisDirection, .axis = input::Axis::Thumbstick, .direction = direction };
    }

    struct ColorOption
    {
        RE::ColorStruct color;

        // the text key of what the color button calls the preset, short enough not to be shrunk on a 2-unit button
        std::string_view nameKey;
    };

    // the Mods Config spec's "beams" color presets are this list plus a UV: change both together
    constexpr std::array<ColorOption, 10> COLOR_OPTIONS{ {
        { .color = { 255, 255, 255 }, .nameKey = "beam.color.fullWhite" },
        { .color = { 220, 232, 255 }, .nameKey = "beam.color.coolWhite" },
        { .color = { 240, 230, 225 }, .nameKey = "beam.color.mostlyWhite" },
        { .color = { 235, 224, 190 }, .nameKey = "beam.color.warmWhite" },
        { .color = { 255, 200, 150 }, .nameKey = "beam.color.warmDim" },
        { .color = { 255, 176, 64 }, .nameKey = "beam.color.amber" },
        { .color = { 255, 210, 210 }, .nameKey = "beam.color.red" },
        { .color = { 210, 255, 210 }, .nameKey = "beam.color.green" },
        { .color = { 190, 190, 255 }, .nameKey = "beam.color.blue" },
        { .color = { 190, 100, 255 }, .nameKey = "beam.color.purple" },
    } };

    int findCurrentColorIndex()
    {
        const auto& current = *ImFl::FlashlightState::flashlightColor;
        for (std::size_t i = 0; i < COLOR_OPTIONS.size(); ++i) {
            const auto& c = COLOR_OPTIONS[i].color;
            if (c.red == current.red && c.green == current.green && c.blue == current.blue) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    std::vector<std::string> goboTextureFilePaths;

    /**
     * The text key of a location's name in a HUD message.
     */
    std::string_view getFlashlightLocationNameKey(const ImFl::FlashlightLocation location)
    {
        switch (location) {
        case ImFl::FlashlightLocation::OnHead:
            return "notify.location.onHead";
        case ImFl::FlashlightLocation::OnPAHead:
            return "notify.location.onPAHead";
        case ImFl::FlashlightLocation::OnWeapon:
            return "notify.location.onWeapon";
        case ImFl::FlashlightLocation::InOffhand:
        case ImFl::FlashlightLocation::InPrimaryHand:
            return "notify.location.inHand";
        }

        return "notify.location.inHand";
    }

    void setConfigModeFlashlightLocation(const ImFl::FlashlightLocation location)
    {
        ImFl::FlashlightState::setFlashlightRuntimeLocationOverride(location);
        ImFl::Utils::turnFlashlightOn();
    }

    // the player was told this opening of the screen that the menu refuses its edits, so it is told once
    bool refusedEditsNotified = false;

    /**
     * Hand beam values of the tuned location, already set in the config, to Mods Config FO4 VR's menu as pending
     * edits, which its Save writes and its Discard takes back: the screen writes no file. One the menu refuses, as
     * when it no longer shows the mod, is not kept: the next load of the config drops it. The player is told once.
     */
    void handOverBeamValues(const std::initializer_list<ImFl::FlashlightBeamValue> values)
    {
        for (const auto value : values) {
            const auto [id, setting] = ImFl::g_config.getFlashlightValueSetting(ImFl::FlashlightState::flashlightLocation, value);
            if (!mods_config::api::ModsConfigFO4Client::get().setPendingValue(id, setting)) {
                logger::warn("Beam value '{}' is not taken by the config menu, and is not kept", id);
                if (!refusedEditsNotified) {
                    refusedEditsNotified = true;
                    ImFl::notify("notify.editsNotKept");
                }
            }
        }
    }

    void loadGoboTextureFiles()
    {
        const std::filesystem::path pathBase{ R"(data\Textures\ImmersiveFlashlightVR\Gobos)" };
        goboTextureFilePaths.clear();

        try {
            if (!std::filesystem::exists(pathBase) || !std::filesystem::is_directory(pathBase)) {
                logger::warn("Gobo texture directory not found: {}", pathBase.string());
            } else {
                for (const auto& entry : std::filesystem::directory_iterator(pathBase)) {
                    if (!entry.is_regular_file()) {
                        continue;
                    }

                    auto extension = entry.path().extension().string();
                    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

                    if (extension != ".dds") {
                        continue;
                    }

                    const auto fullPath = pathBase / entry.path().filename().string();
                    goboTextureFilePaths.emplace_back(fullPath.string());
                }
            }
        } catch (const std::filesystem::filesystem_error& e) {
            logger::warn("Failed to enumerate gobo texture files in {}: {}", pathBase.string(), e.what());
        }

        if (goboTextureFilePaths.empty()) {
            logger::warn("No gobo texture files found.");
            goboTextureFilePaths.emplace_back(R"(data\Textures\Effects\Gobos\FlashlightGobo01.DDS)");
        } else {
            logger::info("Loaded {} gobo texture files", goboTextureFilePaths.size());
        }
    }

    int findCurrentGoboPathIndex()
    {
        if (goboTextureFilePaths.empty()) {
            loadGoboTextureFiles();
        }
        for (std::size_t i = 0; i < goboTextureFilePaths.size(); ++i) {
            if (goboTextureFilePaths[i] == *ImFl::FlashlightState::flashlightGoboPath) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
}

namespace ImFl::config
{
    bool BeamScreen::isOpen() const
    {
        return _ui != nullptr;
    }

    /**
     * Resolve the runtime location, build the UI (which sets the location preview override), and turn the
     * light on so the tuned beam is visible.
     */
    void BeamScreen::open()
    {
        if (isOpen()) {
            return;
        }
        logger::info("Open beam config screen...");
        _closeRequested = false;
        refusedEditsNotified = false;
        FlashlightState::refreshFlashlightLocation();
        createUI();
        Utils::turnFlashlightOn();
    }

    /**
     * Reload the config, clear the preview override, release controller suppression, and detach the UI. The
     * reload keeps the tuned values the menu took, as its previews are overrides of the config, and drops
     * any it refused.
     */
    void BeamScreen::close()
    {
        if (!isOpen()) {
            return;
        }
        _closeRequested = false;

        FlashlightState::setFlashlightRuntimeLocationOverride(std::nullopt);
        g_config.load();
        if (Utils::isFlashlightOn()) {
            FlashlightState::refreshLightValues();
        }

        // unblock player input if needed
        input::suppressor().release(CONTROLLERS_SUPRESS_KEY);

        // release the UI
        vrui::uiManager().detachElement(_ui, true);
        _ui.reset();
        _beamTuningTglBtn.reset();
        _onHeadFLBtn.reset();
        _onPAHeadFLBtn.reset();
        _inHandFLBtn.reset();
        _onWeaponFLBtn.reset();
        _row1ToggleContainer.reset();
        _switchGoboBtn.reset();
        _switchColorBtn.reset();
        _beamValuesPanel.reset();
        _shownGoboPath.clear();
        _shownColorTint.reset();
    }

    /**
     * Handle the beam config screen on every frame update: close it if Exit was pressed or FRIK's config opened.
     */
    void BeamScreen::onFrameUpdate()
    {
        F4CF_PERF_FUNCTION();
        if (!isOpen()) {
            return;
        }

        if (_closeRequested || (frik::api::FRIKApi::inst && frik::api::FRIKApi::inst->isConfigOpen())) {
            close();
            return;
        }

        _ui->setPosition(0, 0, RE::NiNodeUtils::IsVisible(game::getWeaponNode()) ? 6.0f : 0.0f);

        input::suppressor().setAllSuppressed(CONTROLLERS_SUPRESS_KEY, _beamTuningTglBtn->isToggleOn());

        setFlashlightButtonsToggleStateByLocation();

        refreshPresetButtons();

        updateBeamTuningPanelVisibility();

        handleBeamTuningAdjustments();
    }

    /**
     * Adjust the beam (Fade, Radius, FOV) values based on thumbstick input.
     * Fade - the intensity of the beam - primary thumbstick up/down
     * Radius - the distance the beam reaches - primary thumbstick left/right
     * FOV - the spread of the beam - offhand thumbstick up/down
     */
    void BeamScreen::handleBeamTuningAdjustments()
    {
        if (!_beamTuningTglBtn->isToggleOn()) {
            return;
        }

        const auto primaryDirection = input::controllers().getThumbstickPressedDirection(input::Hand::Primary, 0.8f, 0.5f);
        const auto offhandDirection = input::controllers().getThumbstickPressedDirection(input::Hand::Offhand, 0.8f, 0.5f);

        if (primaryDirection.has_value()) {
            input::haptics().trigger(input::Hand::Primary, input::HapticPattern::Tick);
            switch (primaryDirection.value()) {
            case input::Direction::Up:
                *FlashlightState::flashlightFade = fminf(*FlashlightState::flashlightFade + 0.1f, 4.0f);
                markValueTuned(TunedValue::Intensity);
                handOverBeamValues({ FlashlightBeamValue::Fade });
                break;
            case input::Direction::Down:
                *FlashlightState::flashlightFade = fmaxf(*FlashlightState::flashlightFade - 0.1f, 0.2f);
                markValueTuned(TunedValue::Intensity);
                handOverBeamValues({ FlashlightBeamValue::Fade });
                break;
            case input::Direction::Right:
                *FlashlightState::flashlightRadius = min(*FlashlightState::flashlightRadius + 200, 10000);
                markValueTuned(TunedValue::Distance);
                handOverBeamValues({ FlashlightBeamValue::Radius });
                break;
            case input::Direction::Left:
                *FlashlightState::flashlightRadius = max(*FlashlightState::flashlightRadius - 200, 1000);
                markValueTuned(TunedValue::Distance);
                handOverBeamValues({ FlashlightBeamValue::Radius });
                break;
            }
            FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
        }

        if (offhandDirection.has_value()) {
            if (offhandDirection.value() == input::Direction::Up) {
                input::haptics().trigger(input::Hand::Offhand, input::HapticPattern::Tick);
                *FlashlightState::flashlightFov = fminf(*FlashlightState::flashlightFov + 5, 150);
                markValueTuned(TunedValue::Spread);
                handOverBeamValues({ FlashlightBeamValue::Fov });
                FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
            } else if (offhandDirection.value() == input::Direction::Down) {
                input::haptics().trigger(input::Hand::Offhand, input::HapticPattern::Tick);
                *FlashlightState::flashlightFov = fmaxf(*FlashlightState::flashlightFov - 5, 5);
                markValueTuned(TunedValue::Spread);
                handOverBeamValues({ FlashlightBeamValue::Fov });
                FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
            }
        }
    }

    /**
     * Remember which value a thumbstick adjustment just changed, so the values panel can highlight it.
     */
    void BeamScreen::markValueTuned(const TunedValue value)
    {
        _lastTunedValue = value;
        _lastTunedValueTime = nowMillis();
    }

    /**
     * One row of the values panel: the value's name, the value itself at the tab stop so the three line up,
     * and the thumbstick push that tunes it at the right edge. The value and its prompt are highlighted
     * while it is the one the last thumbstick adjustment changed.
     */
    vrui::TextRow BeamScreen::beamValueRow(const std::string_view label, const std::string& value, const TunedValue tunedValue, const input::InputBinding& stick) const
    {
        const auto highlighted = tunedValue == _lastTunedValue && nowMillis() - _lastTunedValueTime < TUNED_VALUE_HIGHLIGHT_MS;
        const auto color = highlighted ? std::optional(render::colors::Yellow) : std::nullopt;
        TextRow row{ .spans = { { .text = std::format("{}\t", label) }, { .text = std::format("{}{}", value, TEXT_PANEL_RIGHT_TAB), .color = color } } };
        const auto promptStart = row.spans.size();
        appendBindingPrompt(row.spans, stick, BEAM_VALUES_PROMPT_STYLE);
        for (auto& span : row.spans | std::views::drop(promptStart)) {
            span.color = color;
        }
        return row;
    }

    /**
     * Paint the preset buttons with the preset they are on: the gobo texture itself as the gobo button's
     * image, the beam color as the color button's tint, each naming its preset below. Runs every frame,
     * since a location switch, a reset or a config reload changes the preset as much as a press does, but
     * touches a button only when what it shows has actually changed - the gobo one loads a texture.
     */
    void BeamScreen::refreshPresetButtons()
    {
        if (const auto& goboPath = *FlashlightState::flashlightGoboPath; goboPath != _shownGoboPath) {
            _shownGoboPath = goboPath;
            _switchGoboBtn->setImage(goboPath);
            const auto goboIndex = findCurrentGoboPathIndex();
            _switchGoboBtn->setBottomText(goboIndex < 0 ? text("beam.gobo") : formatText("beam.gobo.index", goboIndex + 1, goboTextureFilePaths.size()));
        }

        const auto color = render::Color::rgba(FlashlightState::flashlightColor->red, FlashlightState::flashlightColor->green, FlashlightState::flashlightColor->blue);
        if (_shownColorTint != color) {
            _shownColorTint = color;
            _switchColorBtn->setImageTint(color);
            const auto colorIndex = findCurrentColorIndex();
            _switchColorBtn->setBottomText(text(colorIndex < 0 ? "beam.color.custom" : COLOR_OPTIONS[colorIndex].nameKey));
        }
    }

    /**
     * While beam tuning is on the gobo and color buttons give their place in the row to the values panel:
     * the three tuned values are what the thumbsticks are changing, and the presets are not.
     */
    void BeamScreen::updateBeamTuningPanelVisibility() const
    {
        const auto tuning = _beamTuningTglBtn->isToggleOn();
        _switchGoboBtn->setVisibility(!tuning);
        _switchColorBtn->setVisibility(!tuning);
        _beamValuesPanel->setVisibility(tuning);
    }

    /**
     * Switch the beam gobo to the next preset option.
     */
    void BeamScreen::switchBeamGobo()
    {
        const int nextGoboIndex = (findCurrentGoboPathIndex() + 1) % static_cast<int>(goboTextureFilePaths.size());
        *FlashlightState::flashlightGoboPath = goboTextureFilePaths[nextGoboIndex];
        handOverBeamValues({ FlashlightBeamValue::GoboPath });

        FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
    }

    /**
     * Switch the beam color to the next preset option.
     */
    void BeamScreen::switchBeamColor()
    {
        const int nextColorIndex = (findCurrentColorIndex() + 1) % static_cast<int>(COLOR_OPTIONS.size());
        *FlashlightState::flashlightColor = COLOR_OPTIONS[nextColorIndex].color;
        handOverBeamValues({ FlashlightBeamValue::Color });

        FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
    }

    /**
     * Reset to default the flashlight values only for the current selected location, as pending edits of the menu.
     */
    void BeamScreen::resetConfig()
    {
        notify("notify.reset", text(getFlashlightLocationNameKey(FlashlightState::flashlightLocation)));
        g_config.resetFlashlightValuesToDefault(FlashlightState::flashlightLocation);
        handOverBeamValues({ FlashlightBeamValue::Fade, FlashlightBeamValue::Radius, FlashlightBeamValue::Fov, FlashlightBeamValue::Color, FlashlightBeamValue::GoboPath });
        FlashlightState::refreshLightValues(LightRefreshMode::InPlace);
    }

    void BeamScreen::switchingToOnHeadConfig()
    {
        setConfigModeFlashlightLocation(FlashlightLocation::OnHead);
    }

    void BeamScreen::switchingToOnPAHeadConfig()
    {
        setConfigModeFlashlightLocation(FlashlightLocation::OnPAHead);
    }

    void BeamScreen::switchingToInHandConfig()
    {
        setConfigModeFlashlightLocation(FlashlightLocation::InOffhand);
    }

    /**
     * Switch to on-weapon config regardless of what is in hand, the same way the PA head values can be tuned
     * out of power armor. With no weapon in hand the beam is shown from the primary hand instead of the weapon
     * (see Flashlight::adjustFlashlightTransformToHandOrHead), so the values can still be tuned.
     */
    void BeamScreen::switchingToOnWeaponConfig()
    {
        if (!RE::NiNodeUtils::IsVisible(game::getWeaponNode())) {
            notify("notify.noWeapon");
        }
        setConfigModeFlashlightLocation(FlashlightLocation::OnWeapon);
    }

    void BeamScreen::setFlashlightButtonsToggleStateByLocation() const
    {
        if (!Utils::isFlashlightOn()) {
            _row1ToggleContainer->clearToggleState();
            return;
        }
        switch (FlashlightState::flashlightLocation) {
        case FlashlightLocation::OnHead:
            _onHeadFLBtn->setToggleState(true);
            break;
        case FlashlightLocation::OnPAHead:
            _onPAHeadFLBtn->setToggleState(true);
            break;
        case FlashlightLocation::InOffhand:
        case FlashlightLocation::InPrimaryHand:
            _inHandFLBtn->setToggleState(true);
            break;
        case FlashlightLocation::OnWeapon:
            _onWeaponFLBtn->setToggleState(true);
            break;
        }
    }

    /**
     * Create all the beam config UI elements.
     */
    void BeamScreen::createUI()
    {
        _onHeadFLBtn = std::make_shared<UIToggleButtonPanel>("ImFl_OnHeadToggle");
        _onHeadFLBtn->setTopText(text("beam.location"));
        _onHeadFLBtn->setImage("vrui\\flashlight-on-head.DDS");
        _onHeadFLBtn->setBottomText(text("beam.location.onHead"));
        _onHeadFLBtn->setOnToggleHandler([this](UIToggleButtonPanel*, bool) { switchingToOnHeadConfig(); });

        _onPAHeadFLBtn = std::make_shared<UIToggleButtonPanel>("ImFl_OnPAHeadToggle");
        _onPAHeadFLBtn->setTopText(text("beam.location"));
        _onPAHeadFLBtn->setImage("vrui\\flashlight-on-pa-head.DDS");
        _onPAHeadFLBtn->setBottomText(text("beam.location.onPAHead"));
        _onPAHeadFLBtn->setOnToggleHandler([this](UIToggleButtonPanel*, bool) { switchingToOnPAHeadConfig(); });

        _inHandFLBtn = std::make_shared<UIToggleButtonPanel>("ImFl_InHandToggle");
        _inHandFLBtn->setTopText(text("beam.location"));
        _inHandFLBtn->setImage("vrui\\flashlight-in-hand.DDS");
        _inHandFLBtn->setBottomText(text("beam.location.inHand"));
        _inHandFLBtn->setOnToggleHandler([this](UIToggleButtonPanel*, bool) { switchingToInHandConfig(); });

        _onWeaponFLBtn = std::make_shared<UIToggleButtonPanel>("ImFl_OnWeaponToggle");
        _onWeaponFLBtn->setTopText(text("beam.location"));
        _onWeaponFLBtn->setImage("vrui\\flashlight-on-weapon.DDS");
        _onWeaponFLBtn->setBottomText(text("beam.location.onWeapon"));
        _onWeaponFLBtn->setOnToggleHandler([](UIToggleButtonPanel*, bool) { switchingToOnWeaponConfig(); });

        _row1ToggleContainer = std::make_shared<UIToggleGroupContainer>("Row1", UIContainerLayout::HorizontalCenter, 0.3f);
        _row1ToggleContainer->addElement(_onHeadFLBtn);
        _row1ToggleContainer->addElement(_onPAHeadFLBtn);
        _row1ToggleContainer->addElement(_inHandFLBtn);
        _row1ToggleContainer->addElement(_onWeaponFLBtn);
        setFlashlightButtonsToggleStateByLocation();

        _beamTuningTglBtn = std::make_shared<UIToggleButtonPanel>("ImFl_BeamTuningToggle");
        _beamTuningTglBtn->setTopText(text("beam.tuning"));
        _beamTuningTglBtn->setImage("vrui\\beam-tuning.DDS");
        _beamTuningTglBtn->setBottomText(text("beam.tuning.bottom"));
        _beamTuningTglBtn->setOnToggleHandler([this](UIToggleButtonPanel*, bool) {});

        // the image and the bottom line of both preset buttons are the preset itself - see refreshPresetButtons
        _switchGoboBtn = std::make_shared<UIButtonPanel>("ImFl_SwitchGoboButton");
        _switchGoboBtn->setTopText(text("beam.switch"));
        _switchGoboBtn->setOnPressHandler([this](UIButtonPanel*) { switchBeamGobo(); });

        _switchColorBtn = std::make_shared<UIButtonPanel>("ImFl_SwitchColorButton");
        _switchColorBtn->setTopText(text("beam.switch"));
        _switchColorBtn->setImage("vrui\\switch-color.DDS");
        _switchColorBtn->setOnPressHandler([this](UIButtonPanel*) { switchBeamColor(); });

        _beamValuesPanel = std::make_shared<UITextPanel>("ImFl_BeamValues", BEAM_VALUES_PANEL_WIDTH, BEAM_VALUES_PANEL_HEIGHT);
        _beamValuesPanel->setStyle(BEAM_VALUES_PANEL_STYLE);
        _beamValuesPanel->setTabWidth(BEAM_VALUES_TAB_WIDTH);
        _beamValuesPanel->setLineSpacing(BEAM_VALUES_LINE_SPACING);
        _beamValuesPanel->setContent([this](std::vector<TextRow>& rows) {
            // the tuning reads the thumbsticks directly (see handleBeamTuningAdjustments), so the prompts are
            // built from bindings describing exactly those reads; their icons draw the stick's axis
            rows.push_back(beamValueRow(text("beam.value.intensity"),
                std::format("{:.1f}", *FlashlightState::flashlightFade),
                TunedValue::Intensity,
                tuningStick(input::Hand::Primary, input::Direction::UpDown)));
            rows.push_back(beamValueRow(text("beam.value.distance"),
                std::format("{}", *FlashlightState::flashlightRadius),
                TunedValue::Distance,
                tuningStick(input::Hand::Primary, input::Direction::RightLeft)));
            rows.push_back(beamValueRow(text("beam.value.spread"),
                std::format("{:.0f}\xC2\xB0", *FlashlightState::flashlightFov),
                TunedValue::Spread,
                tuningStick(input::Hand::Offhand, input::Direction::UpDown)));
        });

        // the preset buttons and the values panel share the middle of the row, one pair or the other showing
        const auto row2Container = std::make_shared<UIContainer>("Row2", UIContainerLayout::HorizontalCenter, 0.3f);
        row2Container->addElement(_beamTuningTglBtn);
        row2Container->addElement(_switchGoboBtn);
        row2Container->addElement(_switchColorBtn);
        row2Container->addElement(_beamValuesPanel);

        const auto resetBtn = std::make_shared<UIButtonPanel>("ImFl_ResetButton");
        resetBtn->setImage("f4cf\\vrui\\reset.DDS");
        resetBtn->setBottomText(text("beam.reset"));
        resetBtn->setOnPressHandler([this](UIButtonPanel*) { resetConfig(); });

        const auto exitBtn = std::make_shared<UIButtonPanel>("ImFl_ExitButton");
        exitBtn->setImage("f4cf\\vrui\\exit.DDS");
        exitBtn->setBottomText(text("beam.exit"));
        exitBtn->setOnPressHandler([this](UIButtonPanel*) { _closeRequested = true; });

        const auto row3Container = std::make_shared<UIContainer>("Row3", UIContainerLayout::HorizontalCenter, 0.3f);
        row3Container->addElement(resetBtn);
        row3Container->addElement(exitBtn);

        refreshPresetButtons();
        updateBeamTuningPanelVisibility();

        const auto footer = std::make_shared<UITextPanel>("ImFl_BeamFooter");
        footer->setStyle(F4CF_PANEL_STYLE);
        footer->setTextHeight(0.22f);
        footer->setContent([](std::vector<TextRow>& rows) {
            rows.emplace_back(text("beam.footer.perLocation"));
            rows.emplace_back(text("beam.footer.reset"));
            rows.emplace_back(text("beam.footer.save"));
        });

        const auto row4Container = std::make_shared<UIContainer>("Row4", UIContainerLayout::HorizontalCenter, 0.3f);
        row4Container->addElement(footer);

        const auto header = std::make_shared<UITextPanel>("ImFl_Title");
        header->setStyle(UIPanelStyle{ .color = F4CF_PANEL_STYLE.color });
        header->setTextHeight(0.5f);
        header->setContent([](std::vector<TextRow>& rows) { rows.emplace_back(text("beam.title"), std::nullopt, f4cf::render::TextDecoration::Underline); });

        _ui = std::make_shared<UIContainer>("BeamConfig", UIContainerLayout::VerticalUp, 0.35f, 1.6f);
        _ui->addElement(row4Container);
        _ui->addElement(row3Container);
        _ui->addElement(row2Container);
        _ui->addElement(_row1ToggleContainer);
        _ui->addElement(header);

        vrui::uiManager().attachPresetToPrimaryWandTop(_ui, { 0, 0, 0 });
        FlashlightState::setFlashlightRuntimeLocationOverride(FlashlightState::flashlightLocation);
    }
}
