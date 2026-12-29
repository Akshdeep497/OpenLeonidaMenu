#pragma once

#include <cstdint>
#include <string>

#include "core/theme_box.hpp"
#include "ol_loader/process.hpp"

/* The themes that the player puts on the console: a folder for each, with a theme.toml, a header.png and a footer.png.
 * Any of the three may be missing. What cannot be used is left out, with a line in the log. */

namespace ol::loader {

/* Fills in the list, sorted by name, and makes the folder for them if there is none. */
void readThemes(const std::string &folder, ThemeBox &box);

/* Gives the core the pictures of the theme that it asks for. */
class ThemePictures {
  public:
    ThemePictures(const Process &process, uint64_t box, std::string folder)
        : process_(process), box_(box), folder_(std::move(folder)) {}

    void poll();

  private:
    [[nodiscard]] bool give(const OwnTheme &theme, const char *file, int32_t height, size_t place) const;

    Process process_;
    uint64_t box_;
    std::string folder_;
    uint32_t answered_ = 0;
};

} // namespace ol::loader
