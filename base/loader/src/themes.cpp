#include "ol_loader/themes.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <dirent.h>
#include <sys/stat.h>

#include "ol_loader/files.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/picture_fit.hpp"
#include "ol_loader/png_reader.hpp"
#include "ol_loader/theme_text.hpp"

namespace ol::loader {

namespace {

constexpr const char *textFile = "theme.toml";
constexpr const char *headerFile = "header.png";
constexpr const char *footerFile = "footer.png";

/* Case does not matter, as it does not on most computers either. */
bool comesBefore(std::string_view a, std::string_view b) {
    return std::ranges::lexicographical_compare(a, b, [](char x, char y) {
        return std::tolower(static_cast<uint8_t>(x)) < std::tolower(static_cast<uint8_t>(y));
    });
}

/* Without the hidden ones. */
std::vector<std::string> namesIn(const std::string &folder) {
    std::vector<std::string> names;
    if (DIR *const directory = opendir(folder.c_str())) {
        while (const dirent *const entry = readdir(directory)) {
            if (entry->d_name[0] != '.') {
                names.emplace_back(entry->d_name);
            }
        }
        closedir(directory);
    }
    std::ranges::sort(names, comesBefore);
    return names;
}

/* The path of a file in a folder, or nothing. */
std::optional<std::string> findFile(const std::string &folder, std::string_view file) {
    for (const std::string &name : namesIn(folder)) {
        if (!comesBefore(name, file) && !comesBefore(file, name)) {
            return folder + "/" + name;
        }
    }
    return std::nullopt;
}

/* Nothing for one that is larger, or no file. */
std::optional<std::string> readSmallFile(const std::string &path, off_t most) {
    struct stat status = {};
    if (stat(path.c_str(), &status) != 0 || !S_ISREG(status.st_mode) || status.st_size > most) {
        return std::nullopt;
    }
    return readFile(path.c_str());
}

bool isFolder(const std::string &path) {
    struct stat status = {};
    return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}

/* The name has to be the same after it was saved, and fit. */
bool isUsableName(std::string_view name) {
    const auto isControl = [](char letter) { return std::iscntrl(static_cast<uint8_t>(letter)) != 0; };
    return name.size() < OwnTheme::nameSize && !name.starts_with(' ') && !name.ends_with(' ') &&
           std::ranges::none_of(name, isControl);
}

OwnTheme readTheme(const std::string &folder, const std::string &name) {
    constexpr off_t mostText = 0x10000;
    constexpr size_t mostProblems = 8;
    const std::optional<std::string> path = findFile(folder + "/" + name, textFile);
    const std::optional<std::string> text = path ? readSmallFile(*path, mostText) : std::nullopt;
    if (path && !text) {
        log("themes: ", name, "/theme.toml is not used: it cannot be read or is too large");
    }
    auto [theme, problems] = readThemeText(text.value_or(""));
    for (size_t i = 0; i < std::min(problems.size(), mostProblems); i++) {
        log("themes: ", name, "/theme.toml, ", problems[i]);
    }
    if (problems.size() > mostProblems) {
        log("themes: ", name, "/theme.toml has ", problems.size() - mostProblems, " more lines that are not right");
    }
    copyText(theme.name, name.c_str());
    return theme;
}

/* The picture as the menu shows it, or nothing. */
std::optional<std::vector<uint8_t>> readPicture(const std::string &path, int32_t height, uint32_t background,
                                                const char *&problem) {
    constexpr off_t mostBytes = 0x800000;
    const std::optional<std::string> bytes = readSmallFile(path, mostBytes);
    if (!bytes) {
        problem = "it cannot be read or is larger than 8 MB";
        return std::nullopt;
    }
    const PngFile file = readPng({reinterpret_cast<const uint8_t *>(bytes->data()), bytes->size()});
    problem = file.problem;
    if (problem) {
        return std::nullopt;
    }
    return fitPicture(file.image, ThemeBox::pictureWidth, static_cast<uint32_t>(height), background);
}

} // namespace

void readThemes(const std::string &folder, ThemeBox &box) {
    mkdir(folder.c_str(), 0777);
    box.count = 0;
    for (const std::string &name : namesIn(folder)) {
        const std::string path = folder + "/" + name;
        if (!isFolder(path)) {
            continue;
        }
        if (!isUsableName(name)) {
            log("themes: a folder is not used, as its name is too long or has special characters");
        } else if (!findFile(path, textFile) && !findFile(path, headerFile) && !findFile(path, footerFile)) {
            log("themes: ", name, " has no theme.toml, header.png or footer.png");
        } else if (box.count == ThemeBox::most) {
            log("themes: ", name, " is not used, there is only room for ", int32_t{ThemeBox::most});
        } else {
            box.themes[box.count++] = readTheme(folder, name);
        }
    }
    log("themes: ", box.count, " in ", folder);
}

bool ThemePictures::give(const OwnTheme &theme, const char *file, int32_t height, size_t place) const {
    const std::string folder = folder_ + "/" + theme.name;
    const std::optional<std::string> path = findFile(folder, file);
    if (!path) {
        return false;
    }
    const uint32_t ownBackground = theme.colors[static_cast<int32_t>(ColoredPart::Background)];
    const uint32_t background = ownBackground != noColor ? ownBackground : Accent{}.background;
    const char *problem = nullptr;
    const std::optional<std::vector<uint8_t>> pixels = readPicture(*path, height, background, problem);
    if (!pixels) {
        log("themes: ", theme.name, "/", file, " is not used: ", problem);
        return false;
    }
    return process_.write(box_ + place, *pixels);
}

/* `wanted` comes last in the answer, and tells the core that the rest is there. */
void ThemePictures::poll() {
    const uint32_t wanted = process_.read<uint32_t>(box_ + offsetof(ThemeBox, wanted)).value_or(answered_);
    if (wanted == answered_) {
        return;
    }
    answered_ = wanted;
    const uint32_t place = (wanted & ThemeBox::placeMask) - 1;
    if (place >= ThemeBox::most) {
        return;
    }
    std::optional<OwnTheme> theme =
        process_.read<OwnTheme>(box_ + offsetof(ThemeBox, themes) + (place * sizeof(OwnTheme)));
    if (!theme) {
        return;
    }
    theme->name[OwnTheme::nameSize - 1] = '\0';
    const bool hasHeader = give(*theme, headerFile, ThemeBox::headerHeight, offsetof(ThemeBox, header));
    const bool hasFooter = give(*theme, footerFile, ThemeBox::footerHeight, offsetof(ThemeBox, footer));
    log("themes: ", static_cast<const char *>(theme->name), hasHeader ? " with its header" : " without a header",
        hasFooter ? " and its footer" : " and without a footer");
    const uint64_t answer = box_ + offsetof(ThemeBox, answer);
    const uint32_t hasPictures[] = {hasHeader ? 1U : 0U, hasFooter ? 1U : 0U};
    if (process_.write(answer, bytesOf(hasPictures))) {
        static_cast<void>(process_.write(answer + offsetof(ThemeBox::Answer, wanted), bytesOf(wanted)));
    }
}

} // namespace ol::loader
