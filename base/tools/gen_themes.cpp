/* Turns the themes in menu/themes/ into C++ for the core, and their pictures into files for embed_images.py. It reads
 * them with the code that reads the themes of players on the console. Anything wrong with one stops the build. */

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>

#include "core/host.hpp"
#include "ol_loader/theme_folder.hpp"

using namespace ol;
using namespace ol::loader;

namespace {

namespace fs = std::filesystem;

struct Paths {
    fs::path themes;
    fs::path source;
    fs::path headers;
};

[[noreturn]] void fail(const std::string &problem) {
    std::cerr << "themes: " << problem << '\n';
    std::exit(1);
}

/* The default one first, then by name. */
std::vector<std::string> themeNamesIn(const fs::path &folder, const std::string &first) {
    std::vector<std::string> names = foldersIn(folder.string());
    const auto place = std::ranges::find(names, first);
    if (place == names.end()) {
        fail("there is no " + (folder / first).string() + ", which DEFAULT_THEME in menu/config.mk names");
    }
    std::rotate(names.begin(), place, place + 1);
    if (names.size() > Host::mostHeaders) {
        fail("there are more than " + std::to_string(Host::mostHeaders));
    }
    return names;
}

OwnTheme readTheme(const ThemeFolder &folder, const std::string &name) {
    if (!folder.hasUsableName()) {
        fail("the name \"" + name + "\" is too long or has special characters");
    }
    if (!folder.hasFiles()) {
        fail(name + " has no theme.toml or header.png");
    }
    const auto [theme, problems] = folder.readText();
    if (!problems.empty()) {
        fail(name + "/" + problems.front());
    }
    return theme;
}

/* The others look like this one in what they leave out, so it has to say everything. */
void checkFirst(const OwnTheme &theme) {
    if (const std::vector<std::string_view> missing = missingIn(theme); !missing.empty()) {
        fail(std::string(theme.name) + "/theme.toml is the default theme, so it needs " + std::string(missing.front()));
    }
}

/* With what it leaves out from the first one. */
OwnTheme filled(OwnTheme theme, const OwnTheme &first) {
    for (int32_t part = 0; part < coloredPartCount; part++) {
        theme.colors[part] = theme.colors[part] != noColor ? theme.colors[part] : first.colors[part];
    }
    for (int32_t OwnTheme::*const number :
         {&OwnTheme::headerHeight, &OwnTheme::backgroundOpacity, &OwnTheme::radius, &OwnTheme::border,
          &OwnTheme::innerLines, &OwnTheme::titleFont, &OwnTheme::rowFont, &OwnTheme::controls, &OwnTheme::selection}) {
        theme.*number = theme.*number != OwnTheme::notSet ? theme.*number : first.*number;
    }
    return theme;
}

/* As a PPM, which is just a line of text before the pixels. Returns whether there is one. */
bool writeHeader(const ThemeFolder &folder, const OwnTheme &theme, const fs::path &headers) {
    const auto [pixels, lines, problem] =
        folder.readHeader(theme.headerHeight, theme.colors[static_cast<int32_t>(ColoredPart::Background)]);
    if (!problem.empty()) {
        fail(std::string(theme.name) + "/" + problem);
    }
    if (pixels.empty()) {
        return false;
    }
    std::ofstream out(headers / (std::string(theme.name) + ".ppm"), std::ios::binary);
    out << "P6 " << ThemeBox::headerWidth << ' ' << lines << " 255\n";
    out.write(reinterpret_cast<const char *>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    return true;
}

void writeTheme(std::ostream &out, const OwnTheme &theme) {
    out << "    {\n        .name = " << std::quoted(theme.name) << ",\n        .look = {\n            .colors = {";
    for (int32_t part = 0; part < coloredPartCount; part++) {
        out << "0x" << std::hex << std::setw(6) << std::setfill('0') << theme.colors[part] << std::dec << ", ";
    }
    out << "},\n            .headerHeight = " << theme.headerHeight
        << ",\n            .backgroundOpacity = " << theme.backgroundOpacity
        << ",\n            .radius = " << theme.radius << ",\n            .border = " << theme.border
        << ",\n            .innerLines = " << theme.innerLines << ",\n            .titleFont = static_cast<TextFont>("
        << theme.titleFont << "),\n            .rowFont = static_cast<TextFont>(" << theme.rowFont
        << "),\n            .controls = static_cast<ControlShape>(" << theme.controls
        << "),\n            .selection = static_cast<SelectionShape>(" << theme.selection << "),\n        },\n    },\n";
}

void generate(const Paths &paths, const std::string &firstName) {
    fs::remove_all(paths.headers);
    fs::create_directories(paths.headers);
    std::vector<OwnTheme> themes;
    for (const std::string &name : themeNamesIn(paths.themes, firstName)) {
        const ThemeFolder folder(paths.themes.string(), name);
        const OwnTheme theme = readTheme(folder, name);
        if (themes.empty()) {
            checkFirst(theme);
        }
        themes.push_back(filled(theme, themes.empty() ? theme : themes.front()));
        const bool hasHeader = writeHeader(folder, themes.back(), paths.headers);
        if (themes.size() == 1 && !hasHeader) {
            fail(name + " is the default theme, so it needs a header.png");
        }
    }
    std::ofstream out(paths.source);
    out << "/* Generated by base/tools/gen_themes.cpp from menu/themes/. Do not edit. */\n\n"
           "#include \"ol/theme.hpp\"\n\nnamespace ol {\n\nstatic constexpr BuiltInTheme themes[] = {\n";
    for (const OwnTheme &theme : themes) {
        writeTheme(out, theme);
    }
    out << "};\n\nconst List<const BuiltInTheme> builtInThemes = themes;\n\n} // namespace ol\n";
}

} // namespace

int main(int count, char **arguments) {
    if (count != 5) {
        std::cerr << "gen_themes <folder of the themes> <name of the default one> <out.cpp> <folder for the headers>\n";
        return 1;
    }
    generate({.themes = arguments[1], .source = arguments[3], .headers = arguments[4]}, arguments[2]);
    return 0;
}
