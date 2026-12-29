#pragma once

#include "core/host.hpp"
#include "core/images.hpp"
#include "ol/settings.hpp"
#include "ol/theme.hpp"

/* The themes to choose from: those of the menu, and behind them the ones that the player put on the console. */

namespace ol {

/* Makes themeNames. Before the settings are loaded, which may name one of them. */
void resetThemes();

/* Saves a theme of the menu by its number, and one of the player by its name. When that one is gone, it stays in the
 * list and looks like the first theme. */
extern const ChoiceText themeText;

/* The colors of a theme by its place in themeNames. */
Accent accentAt(int32_t place);

/* The color of a part that is not simply one of the accent, or noColor. */
uint32_t specialColor(const Theme &theme, ColoredPart part);

/* What the menu looks like now: the settings, and in place of those at their normal value what the theme says. */
Theme shownTheme();

/* Which pictures the menu shows: 0 for its own one, or a number for one of the player's. */
struct Art {
    uint32_t header = 0;
    uint32_t footer = 0;
};

/* Asks for the pictures of the theme when it changed. Call it once per frame. */
void updateArt();
Art currentArt();

/* The number may not be 0. */
NumberedUrl artUrl(uint32_t number);

/* The player's picture with this URL, or an empty one when it is not there, or not any more. */
Picture artAt(const char *url);

} // namespace ol
