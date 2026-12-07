#include "ModTexts.h"

#include "core/game/GameTranslations.h"

namespace ImFl
{
    /**
     * Load the mod's texts into the framework's `common::Texts` under the mod's name, in the game's language:
     * `Interface\Translations\ImmersiveFlashlightVR_<language>.txt`, then `_en.txt` there, which the build writes from
     * `data/strings/`. Mods Config FO4 VR's menu language, where it is installed, is loaded in place of the game's, and
     * again as the player picks another.
     */
    void loadTexts()
    {
        common::Texts::get().load(Version::PROJECT, game::gameLanguage());
    }
}
