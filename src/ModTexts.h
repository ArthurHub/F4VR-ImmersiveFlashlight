#pragma once

#include <string>
#include <string_view>

#include "core/common/Texts.h"
#include "core/game/GameUtils.h"

namespace ImFl
{
    void loadTexts();

    /**
     * Show the HUD message of a text key, its placeholders filled with the arguments.
     */
    template <typename... Args>
    void notify(const std::string_view key, const Args&... args)
    {
        game::showNotification(common::formatText(key, args...));
    }
}
