#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "Config.h"
#include "core/common/CommonUtils.h"
#include "core/common/TomlEditor.h"

// The mod's config: data/config/ImmersiveFlashlightVR.toml, embedded in this executable as in the mod's DLL, its
// values as Config reads them, its update from the mod's INI, and the Mods Config spec beside it.

using f4cf::common::fEqual;
using ImFl::Config;
using ImFl::FlashlightBeamValue;
using ImFl::FlashlightLocation;

namespace
{
    constexpr auto MAIN = "ImmersiveFlashlightVR";

    /**
     * The mod's config, with its load of a TOML table open to the tests.
     */
    class TestConfig : public Config
    {
    public:
        using Config::loadConfigInternal;
    };

    /**
     * A folder of its own under the temp folder, removed with what it holds at its end.
     */
    class TempFolder
    {
    public:
        TempFolder()
            : _path(std::filesystem::temp_directory_path() / std::format("ImFlTests-{}", std::chrono::steady_clock::now().time_since_epoch().count()))
        {
            std::filesystem::create_directories(_path);
        }

        ~TempFolder()
        {
            std::error_code ec;
            std::filesystem::remove_all(_path, ec);
        }

        TempFolder(const TempFolder&) = delete;
        TempFolder& operator=(const TempFolder&) = delete;

        std::string file(const std::string_view name) const
        {
            return (_path / name).string();
        }

    private:
        std::filesystem::path _path;
    };

    void writeFile(const std::string& path, const std::string_view text)
    {
        std::ofstream file(path, std::ios::binary);
        file << text;
    }

    /**
     * The shipped config as the DLL embeds it.
     */
    toml::table shippedToml()
    {
        auto parsed = f4cf::common::parseToml(f4cf::common::getEmbeddedResourceAsString(MAIN, IDR_CONFIG), "the shipped config");
        REQUIRE(parsed.has_value());
        return std::move(*parsed);
    }

    /**
     * A config of the given TOML text, read as a load reads the file.
     */
    std::unique_ptr<TestConfig> loadedFrom(const std::string_view text)
    {
        auto parsed = f4cf::common::parseToml(text, "the test's config");
        REQUIRE(parsed.has_value());
        auto config = std::make_unique<TestConfig>();
        config->loadConfigInternal(*parsed);
        return config;
    }

    nlohmann::json specJson()
    {
        std::ifstream file(MOD_SPEC_DIR "/spec.json");
        REQUIRE(file.good());
        return nlohmann::json::parse(file);
    }

    /**
     * A spec setting's storage path (section, key) and its default.
     */
    struct SpecDefault
    {
        std::vector<std::string> path;
        nlohmann::json value;
    };

    /**
     * Every default the spec gives, by the storage path of its setting. An activation sphere's setting stores a section,
     * and its keys each have their own default; a key set to false is one the sphere's page doesn't show.
     */
    void collectSpecDefaults(const nlohmann::json& node, std::vector<SpecDefault>& out)
    {
        if (node.is_object()) {
            if (node.contains("storage")) {
                const auto path = node["storage"]["path"].get<std::vector<std::string>>();
                if (node.contains("default")) {
                    out.push_back({ path, node["default"] });
                }
                if (node.contains("keys")) {
                    for (const auto& [key, value] : node["keys"].items()) {
                        if (value.is_object() && value.contains("default")) {
                            auto keyPath = path;
                            keyPath.push_back(key);
                            out.push_back({ keyPath, value["default"] });
                        }
                    }
                }
            }
            for (const auto& [_, child] : node.items()) {
                collectSpecDefaults(child, out);
            }
        } else if (node.is_array()) {
            for (const auto& child : node) {
                collectSpecDefaults(child, out);
            }
        }
    }

    /**
     * A TOML value as JSON, to compare with the spec's.
     */
    nlohmann::json toJson(const toml::node& node)
    {
        if (const auto* table = node.as_table()) {
            auto out = nlohmann::json::object();
            for (const auto& [key, value] : *table) {
                out[std::string(key.str())] = toJson(value);
            }
            return out;
        }
        if (const auto* array = node.as_array()) {
            auto out = nlohmann::json::array();
            for (const auto& value : *array) {
                out.push_back(toJson(value));
            }
            return out;
        }
        if (node.is_boolean()) {
            return *node.value<bool>();
        }
        if (node.is_integer()) {
            return *node.value<std::int64_t>();
        }
        if (node.is_floating_point()) {
            return *node.value<double>();
        }
        return node.value<std::string>().value_or("");
    }

    /**
     * Whether two JSON values are the same, a number as another of its value (2000 and 2000.0, 1.1 as float and double).
     */
    bool sameValue(const nlohmann::json& left, const nlohmann::json& right)
    {
        if (left.is_number() && right.is_number()) {
            return fEqual(left.get<float>(), right.get<float>());
        }
        if (left.is_object() && right.is_object()) {
            if (left.size() != right.size()) {
                return false;
            }
            for (const auto& [key, value] : left.items()) {
                if (!right.contains(key) || !sameValue(value, right[key])) {
                    return false;
                }
            }
            return true;
        }
        if (left.is_array() && right.is_array()) {
            if (left.size() != right.size()) {
                return false;
            }
            for (std::size_t i = 0; i < left.size(); i++) {
                if (!sameValue(left[i], right[i])) {
                    return false;
                }
            }
            return true;
        }
        return left == right;
    }

    const toml::node* tomlNode(const toml::table& table, const std::vector<std::string>& path)
    {
        const toml::node* node = &table;
        for (const auto& part : path) {
            const auto* current = node->as_table();
            node = current ? current->get(part) : nullptr;
            if (!node) {
                return nullptr;
            }
        }
        return node;
    }

    bool sameColor(const RE::ColorStruct& color, const std::uint8_t red, const std::uint8_t green, const std::uint8_t blue)
    {
        return color.red == red && color.green == green && color.blue == blue;
    }

    bool sameTransform(const RE::NiTransform& left, const RE::NiTransform& right)
    {
        for (int row = 0; row < 3; row++) {
            const auto& l = left.rotate.entry[row];
            const auto& r = right.rotate.entry[row];
            if (!fEqual(l.x, r.x) || !fEqual(l.y, r.y) || !fEqual(l.z, r.z)) {
                return false;
            }
        }
        return fEqual(left.translate.x, right.translate.x) && fEqual(left.translate.y, right.translate.y) && fEqual(left.translate.z, right.translate.z) &&
               fEqual(left.scale, right.scale);
    }

    constexpr FlashlightLocation ALL_LOCATIONS[] = {
        FlashlightLocation::OnHead, FlashlightLocation::OnPAHead, FlashlightLocation::InOffhand, FlashlightLocation::InPrimaryHand, FlashlightLocation::OnWeapon,
    };
    constexpr FlashlightBeamValue ALL_BEAM_VALUES[] = {
        FlashlightBeamValue::Fade, FlashlightBeamValue::Radius, FlashlightBeamValue::Fov, FlashlightBeamValue::Color, FlashlightBeamValue::GoboPath,
    };
}

TEST_CASE("Config: the shipped config loads, its lists and sections whole")
{
    Config config;
    config.loadEmbeddedDefaultOnly();

    // each entry of a list is read, none dropped as malformed
    const auto toml = shippedToml();
    const auto listSize = [&toml](const char* section, const char* key) { return toml[section][key].as_array()->size(); };
    CHECK(config.headLightKeywordNames.size() == listSize("ImFl_HeadgearRestriction", "aHeadLightKeywords"));
    CHECK(config.headLightAllowList.size() == listSize("ImFl_HeadgearRestriction", "aHeadLightAllowList"));
    CHECK(config.headLightDenyList.size() == listSize("ImFl_HeadgearRestriction", "aHeadLightDenyList"));
    CHECK(config.weaponFlashlightAutoDetectPlugins.size() == listSize("ImFl_WeaponMount", "aWeaponFlashlightAutoDetectPlugins"));
    CHECK(config.weaponFlashlightMeshNodes.size() == listSize("ImFl_WeaponMount", "aWeaponFlashlightMeshNodes"));
    CHECK(config.npcDetectionLosCollisionFilter == Config::DEFAULT_LOS_COLLISION_FILTER);

    // the activation spheres, each read from its own section
    CHECK(config.bodyActivation.section == "ImFl_BodyActivationSphere");
    CHECK(config.headActivation.section == "ImFl_HeadActivationSphere");
    CHECK(config.primaryHandActivation.section == "ImFl_PrimaryHandActivationSphere");
    CHECK(config.bodyActivation.zonePA.has_value());
    CHECK(config.headActivation.secondary.type == f4cf::input::ActivationType::LongPress);
}

TEST_CASE("Config: a beam color is read from its { rgb } table as the light form's bytes")
{
    const auto configHolder = loadedFrom(R"(
[ImmersiveFlashlightVR]
cFlashlightOnHeadColor = { rgb = [255, 0, 128] }
cFlashlightInHandColor = { rgb = [1, 2, 3] }
)");
    const auto& config = *configHolder;

    CHECK(sameColor(config.flashlightOnHeadColor, 255, 0, 128));
    CHECK(sameColor(config.flashlightInHandColor, 1, 2, 3));
    CHECK(config.flashlightOnHeadColor.alpha == 0);
}

TEST_CASE("Config: a power-armor value the config doesn't have is the matching value out of power armor")
{
    const auto configHolder = loadedFrom(R"(
[ImmersiveFlashlightVR]
fFlashlightOnHeadFade = 0.5
iFlashlightOnHeadRadius = 1234
fFlashlightOnHeadFov = 77.0
cFlashlightOnHeadColor = { rgb = [10, 20, 30] }
sFlashlightOnHeadGoboPath = "head.dds"
tFlashlightOnHeadTransform = { pos = [1.0, 2.0, 3.0], scale = 1.0 }

[ImFl_HandMount]
tFlashlightMeshTransform = { pos = [4.0, 5.0, 6.0], scale = 1.3 }
tFlashlightMeshTransformOverhand = { pos = [7.0, 8.0, 9.0], scale = 1.3 }

[ImFl_BodyStow]
tFlashlightBodyTransform = { pos = [1.0, 1.0, 1.0], scale = 1.4 }
)");
    const auto& config = *configHolder;

    CHECK(fEqual(config.flashlightOnPAHeadFade, 0.5f));
    CHECK(config.flashlightOnPAHeadRadius == 1234);
    CHECK(fEqual(config.flashlightOnPAHeadFov, 77.0f));
    CHECK(sameColor(config.flashlightOnPAHeadColor, 10, 20, 30));
    CHECK(config.flashlightOnPAHeadGoboPath == "head.dds");
    CHECK(sameTransform(config.flashlightOnPAHeadTransform, config.flashlightOnHeadTransform));
    CHECK(sameTransform(config.flashlightMeshTransformPA, config.flashlightMeshTransform));
    CHECK(sameTransform(config.flashlightMeshTransformOverhandPA, config.flashlightMeshTransformOverhand));
    CHECK(sameTransform(config.flashlightBodyTransformPA, config.flashlightBodyTransform));
    CHECK(config.flashlightHandPosePA.toFloats() == config.flashlightHandPose.toFloats());
    CHECK(config.flashlightHandPoseOverhandPA.toFloats() == config.flashlightHandPoseOverhand.toFloats());
}

TEST_CASE("Config: a headgear allow or deny entry is a local FormID and its plugin, and a malformed one is skipped")
{
    const auto configHolder = loadedFrom(R"(
[ImFl_HeadgearRestriction]
aHeadLightAllowList = ["0F6D86|Fallout4.esm", " 0x1A | My Mod.esp ", "no pipe", "zz|Bad.esp", "|Empty.esp", "123|"]
)");
    const auto& config = *configHolder;

    REQUIRE(config.headLightAllowList.size() == 2);
    CHECK(config.headLightAllowList[0] == std::pair<std::uint32_t, std::string>{ 0x0F6D86, "Fallout4.esm" });
    CHECK(config.headLightAllowList[1] == std::pair<std::uint32_t, std::string>{ 0x1A, "My Mod.esp" });
}

TEST_CASE("Config: the line-of-sight collision filter is hex, and the default when empty or not a number")
{
    CHECK(loadedFrom("[ImFl_NpcDetection]\nsNpcDetectionLosCollisionFilter = \"0x10\"\n")->npcDetectionLosCollisionFilter == 0x10);
    CHECK(loadedFrom("[ImFl_NpcDetection]\nsNpcDetectionLosCollisionFilter = \"0000002A\"\n")->npcDetectionLosCollisionFilter == 0x2A);
    CHECK(loadedFrom("[ImFl_NpcDetection]\nsNpcDetectionLosCollisionFilter = \"\"\n")->npcDetectionLosCollisionFilter == Config::DEFAULT_LOS_COLLISION_FILTER);
    CHECK(loadedFrom("[ImFl_NpcDetection]\nsNpcDetectionLosCollisionFilter = \"nope\"\n")->npcDetectionLosCollisionFilter == Config::DEFAULT_LOS_COLLISION_FILTER);
}

TEST_CASE("Config: a sound level stays within 0..500, and a beam glow intensity is not negative")
{
    const auto configHolder = loadedFrom(R"(
[ImFl_NpcDetection]
iNpcDetectionDirectSoundLevel = 9000
iNpcDetectionLitSpotSoundLevel = -5

[ImFl_BeamGlow]
fBeamGlowBaseIntensity = -1.0
fBeamGlowIntensity = -0.5
)");
    const auto& config = *configHolder;

    CHECK(config.npcDetectionDirectSoundLevel == 500);
    CHECK(config.npcDetectionLitSpotSoundLevel == 0);
    CHECK(fEqual(config.beamGlowBaseIntensity, 0.0f));
    CHECK(fEqual(config.beamGlowIntensity, 0.0f));
}

TEST_CASE("Config: each beam value's setting names a key of the shipped config and a setting of the spec")
{
    Config config;
    config.loadEmbeddedDefaultOnly();
    const auto toml = shippedToml();

    std::vector<SpecDefault> specDefaults;
    collectSpecDefaults(specJson(), specDefaults);

    for (const auto location : ALL_LOCATIONS) {
        for (const auto value : ALL_BEAM_VALUES) {
            const auto [id, current] = config.getFlashlightValueSetting(location, value);
            INFO(id);
            const auto colon = id.find(':');
            REQUIRE(colon != std::string::npos);
            const std::vector<std::string> path{ id.substr(colon + 1), id.substr(0, colon) };

            CHECK(tomlNode(toml, path) != nullptr);
            CHECK(std::ranges::any_of(specDefaults, [&path](const SpecDefault& setting) { return setting.path == path; }));
        }
    }
}

TEST_CASE("Config: both hands share the in-hand beam values, and a color is handed to the menu as its TOML table")
{
    Config config;
    config.loadEmbeddedDefaultOnly();
    config.flashlightInHandColor = { .red = 1, .green = 22, .blue = 255, .alpha = 0 };

    const auto [offhandId, offhandColor] = config.getFlashlightValueSetting(FlashlightLocation::InOffhand, FlashlightBeamValue::Color);
    const auto [primaryId, primaryColor] = config.getFlashlightValueSetting(FlashlightLocation::InPrimaryHand, FlashlightBeamValue::Color);
    CHECK(offhandId == "cFlashlightInHandColor:ImmersiveFlashlightVR");
    CHECK(primaryId == offhandId);
    CHECK(std::get<std::string>(offhandColor) == "{ rgb = [1, 22, 255] }");
    CHECK(std::get<std::string>(primaryColor) == "{ rgb = [1, 22, 255] }");

    const auto [radiusId, radius] = config.getFlashlightValueSetting(FlashlightLocation::OnWeapon, FlashlightBeamValue::Radius);
    CHECK(radiusId == "iFlashlightOnWeaponRadius:ImmersiveFlashlightVR");
    CHECK(std::get<int>(radius) == config.flashlightOnWeaponRadius);
}

TEST_CASE("Config: a reset of a location's beam values sets the shipped ones, and leaves the other locations")
{
    Config shipped;
    shipped.loadEmbeddedDefaultOnly();

    Config config;
    config.loadEmbeddedDefaultOnly();
    config.flashlightOnHeadFade = 9.0f;
    config.flashlightOnHeadRadius = 1;
    config.flashlightOnHeadGoboPath = "changed.dds";
    config.flashlightInHandFov = 9.0f;

    config.resetFlashlightValuesToDefault(FlashlightLocation::OnHead);

    CHECK(fEqual(config.flashlightOnHeadFade, shipped.flashlightOnHeadFade));
    CHECK(config.flashlightOnHeadRadius == shipped.flashlightOnHeadRadius);
    CHECK(config.flashlightOnHeadGoboPath == shipped.flashlightOnHeadGoboPath);
    CHECK(fEqual(config.flashlightInHandFov, 9.0f));

    config.resetFlashlightValuesToDefault(FlashlightLocation::InPrimaryHand);
    CHECK(fEqual(config.flashlightInHandFov, shipped.flashlightInHandFov));
}

TEST_CASE("Config: the mod's INI config is updated into the TOML, its beam colors as tables and its lists as arrays")
{
    const TempFolder folder;
    writeFile(folder.file("ImmersiveFlashlightVR.ini"), R"([ImmersiveFlashlightVR]
iFlashlightLocation = 2
iFlashlightOnHeadColorRed = 10
iFlashlightOnHeadColorGreen = 20
iFlashlightOnHeadColorBlue = 30
iFlashlightInHandColorRed = 300

[ImFl_HeadgearRestriction]
sHeadLightKeywords = ArmorBodyPartHead, , MyKeyword
sHeadLightDenyList = 0316D4|Fallout4.esm, 1234|MyMod.esp

[ImFl_WeaponMount]
sWeaponFlashlightMeshNodes = AddOnNode,LightNode

[Debug]
iVersion = 17
)");

    Config shipped;
    shipped.loadEmbeddedDefaultOnly();

    // Never destroyed: the switch starts the file watch on a thread of its own that keeps the config.
    auto& config = *new Config();
    config.switchConfigFile(folder.file("ImmersiveFlashlightVR.toml"));

    CHECK(config.flashlightConfigLocation == ImFl::FlashlightConfigLocation::InPrimaryHand);

    // the three channels of a location, each kept within 0..255, and a channel the INI doesn't have is the shipped one
    CHECK(sameColor(config.flashlightOnHeadColor, 10, 20, 30));
    CHECK(sameColor(config.flashlightInHandColor, 255, shipped.flashlightInHandColor.green, shipped.flashlightInHandColor.blue));
    // a location the INI has no color of keeps the shipped color
    CHECK(sameColor(config.flashlightOnWeaponColor, shipped.flashlightOnWeaponColor.red, shipped.flashlightOnWeaponColor.green, shipped.flashlightOnWeaponColor.blue));

    CHECK(config.headLightKeywordNames == std::vector<std::string>{ "ArmorBodyPartHead", "MyKeyword" });
    CHECK(config.headLightDenyList == std::vector<std::pair<std::uint32_t, std::string>>{ { 0x0316D4, "Fallout4.esm" }, { 0x1234, "MyMod.esp" } });
    CHECK(config.weaponFlashlightMeshNodes == std::vector<std::string>{ "AddOnNode", "LightNode" });
    // a list the INI doesn't have is the shipped one
    CHECK(config.headLightAllowList == shipped.headLightAllowList);
}

TEST_CASE("Config: each default of the Mods Config spec is the shipped config's value")
{
    const auto toml = shippedToml();
    std::vector<SpecDefault> specDefaults;
    collectSpecDefaults(specJson(), specDefaults);
    REQUIRE_FALSE(specDefaults.empty());

    for (const auto& [path, value] : specDefaults) {
        const auto* node = tomlNode(toml, path);
        const auto pathText = std::format("{}", path);
        if (!node) {
            FAIL_CHECK(std::format("{}: the shipped config has no such key", pathText));
            continue;
        }
        const auto shippedValue = toJson(*node);
        if (!sameValue(value, shippedValue)) {
            FAIL_CHECK(std::format("{}: the spec's default is {}, the shipped config's {}", pathText, value.dump(), shippedValue.dump()));
        }
    }
}
