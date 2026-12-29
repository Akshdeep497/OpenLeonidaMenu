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
 * Reads a theme.toml. It knows the part of TOML that a theme needs: `name = value` lines with a text in quotes or a
 * whole number, and comments. A line that cannot be used changes nothing, and is one of the problems.
 */
ThemeText readThemeText(std::string_view text);

} // namespace ol::loader
