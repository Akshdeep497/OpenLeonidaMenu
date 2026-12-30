#include "ol_loader/theme_folder.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string_view>

#include <dirent.h>
#include <sys/stat.h>

#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/picture_fit.hpp"
#include "ol_loader/png_reader.hpp"

namespace ol::loader {

namespace {

constexpr const char *textFile = "theme.toml";
constexpr const char *headerFile = "header.png";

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

HeaderFile unused(const std::string &problem) {
    return {.problem = std::string(headerFile) + " is not used: " + problem};
}

} // namespace

std::vector<std::string> foldersIn(const std::string &folder) {
    std::vector<std::string> names = namesIn(folder);
    std::erase_if(names, [&](const std::string &name) { return !isFolder(folder + "/" + name); });
    return names;
}

bool ThemeFolder::hasUsableName() const {
    const auto isControl = [](char letter) { return std::iscntrl(static_cast<uint8_t>(letter)) != 0; };
    return name_.size() < OwnTheme::nameSize && !name_.starts_with(' ') && !name_.ends_with(' ') &&
           std::ranges::none_of(name_, isControl);
}

bool ThemeFolder::hasFiles() const {
    return findFile(path_, textFile) || findFile(path_, headerFile);
}

ThemeText ThemeFolder::readText() const {
    constexpr off_t mostBytes = 0x10000;
    const std::optional<std::string> path = findFile(path_, textFile);
    const std::optional<std::string> text = path ? readSmallFile(*path, mostBytes) : std::nullopt;
    ThemeText out = readThemeText(text.value_or(""));
    for (std::string &problem : out.problems) {
        problem.insert(0, std::string(textFile) + ", ");
    }
    if (path && !text) {
        out.problems.push_back(std::string(textFile) + " is not used: it cannot be read or is too large");
    }
    copyText(out.theme.name, name_.c_str());
    return out;
}

HeaderFile ThemeFolder::readHeader(const OwnTheme &theme) const {
    constexpr off_t mostBytes = 0x800000;
    const std::optional<std::string> path = findFile(path_, headerFile);
    if (!path) {
        return {};
    }
    const std::optional<std::string> bytes = readSmallFile(*path, mostBytes);
    if (!bytes) {
        return unused("it cannot be read or is larger than 8 MB");
    }
    const PngFile file = readPng({reinterpret_cast<const uint8_t *>(bytes->data()), bytes->size()});
    if (file.problem) {
        return unused(file.problem);
    }
    const uint32_t background = theme.colors[static_cast<int32_t>(ColoredPart::Background)];
    const int32_t height = theme.headerHeight == OwnTheme::notSet ? ThemeBox::fullHeader : theme.headerHeight;
    const int32_t lines = ThemeBox::headerLines(height);
    return {
        .pixels = fitPicture(file.image, ThemeBox::headerWidth, static_cast<uint32_t>(lines),
                             background != noColor ? background : 0),
        .lines = lines,
    };
}

} // namespace ol::loader
