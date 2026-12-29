#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/theme_box.hpp"

namespace ol::loader {

struct ThemeText {
    OwnTheme theme; /* without its name */
    std::vector<std::string> problems;
};

/*
 * Reads a theme.ini: `key = value` lines, with the words of the menu as keys. Case, spaces and signs in them do not
 * matter. A line that cannot be used changes nothing, and is one of the problems.
 */
ThemeText readThemeText(std::string_view text);

} // namespace ol::loader
