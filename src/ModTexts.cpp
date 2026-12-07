#include "ModTexts.h"

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "core/game/GameTranslations.h"

namespace ImFl
{
    /**
     * Load the mod's texts into the framework's `common::Texts` under the mod's name, in the game's language:
     * `Interface\Translations\ImmersiveFlashlightVR_<language>.txt` and `_en.txt` there, then the English embedded in
     * the DLL (`data/strings/ImmersiveFlashlightVR_en.txt`). Mods Config FO4 VR's menu language, where it is installed,
     * is loaded in place of the game's, and again as the player picks another.
     */
    void loadTexts()
    {
        const auto english = common::getEmbeddedResourceAsStringIfExists(IDR_STRINGS);
        if (!english) {
            logger::error("The embedded texts are not found: the mod shows their keys");
        }
        common::Texts::get().load(Version::PROJECT, english.value_or(std::string()), game::gameLanguage());
    }
}
