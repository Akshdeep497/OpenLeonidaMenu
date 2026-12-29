#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/picture.hpp"
#include "ol_loader/theme_text.hpp"
#include "ol_loader/themes.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>

using namespace ol;
using namespace ol::loader;

namespace {

uint32_t colorOf(const OwnTheme &theme, ColoredPart part) {
    return theme.colors[static_cast<int32_t>(part)];
}

std::string pictureOf(uint32_t width, uint32_t height, const Color &color) {
    return writePng({.width = width, .height = height, .pixels = std::vector<Color>(size_t{width} * height, color)});
}

/* A folder with themes, and what the core does with them. */
struct Player {
    SongFolder folder;
    std::unique_ptr<ThemeBox> box = std::make_unique<ThemeBox>();
    ThemePictures pictures{Process(1), reinterpret_cast<uint64_t>(box.get()), folder.path()};

    void add(const std::string &theme) const { std::filesystem::create_directory(folder.path(theme)); }
    void add(const std::string &theme, const std::string &file, const std::string &bytes) const {
        add(theme);
        folder.write(theme + "/" + file, bytes);
    }

    const ThemeBox::Answer &ask(uint32_t place) {
        const uint32_t number = (box->wanted >> ThemeBox::placeBits) + 1;
        box->wanted = (number << ThemeBox::placeBits) | (place + 1);
        pictures.poll();
        return box->answer;
    }
};

} // namespace

TEST(readsAWholeTheme) {
    const auto [theme, problems] = readThemeText(R"(# My theme
left = "#E8705A"
right = '#3a1a3c'
text = "#FFFFFF"   # white

title_bar_left = "#000001"
title_bar_right="#000002"
  selected_row_left = "#000003"# no space
background = "#000004"
values = "#000005"
bar_opacity = 60 # not much
background_opacity = 0
corner_radius = 0
title_font = "machine"
option_font = "sans_bold")");
    CHECK(problems.empty());
    CHECK_EQUAL(theme.left, 0xE8705AU);
    CHECK_EQUAL(theme.right, 0x3A1A3CU);
    CHECK_EQUAL(theme.text, 0xFFFFFFU);
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBarLeft), 1U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBarRight), 2U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::SelectionLeft), 3U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::Background), 4U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::ValueText), 5U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::Icons), noColor);
    CHECK_EQUAL(theme.barOpacity, 60);
    CHECK_EQUAL(theme.backgroundOpacity, 0);
    CHECK_EQUAL(theme.radius, 0);
    CHECK_EQUAL(theme.titleFont, 6);
    CHECK_EQUAL(theme.rowFont, 4);
}

TEST(knowsEveryPartAndFont) {
    constexpr const char *parts[] = {
        "title_bar_left",
        "title_bar_right",
        "selected_row_left",
        "selected_row_right",
        "controls_left",
        "controls_right",
        "background",
        "titles",
        "headings",
        "options",
        "values",
        "icons",
    };
    CHECK_EQUAL(count(parts), coloredPartCount);
    for (int32_t part = 0; part < count(parts); part++) {
        CHECK_EQUAL(readThemeText(std::string(parts[part]) + " = \"#123456\"").theme.colors[part], 0x123456U);
    }
    constexpr const char *fonts[] = {
        "condensed", "regular", "bold", "sans", "sans_bold", "book", "machine", "headline", "handwriting",
    };
    for (int32_t font = 0; font < count(fonts); font++) {
        CHECK_EQUAL(readThemeText(std::string("title_font = \"") + fonts[font] + '"').theme.titleFont, font);
    }
}

TEST(readsTheExampleOfTheDocs) {
    constexpr std::string_view start = "```toml\n";
    std::ifstream file("base/docs/THEMES.md");
    const std::string page{std::istreambuf_iterator<char>(file), {}};
    const size_t from = page.find(start) + start.size();
    const auto [theme, problems] = readThemeText(page.substr(from, page.find("```", from) - from));
    CHECK(problems.empty());
    CHECK_EQUAL(theme.left, 0xFF7A3CU);
    CHECK_EQUAL(theme.titleFont, 7);
}

TEST(everythingInAThemeIsOptional) {
    for (const char *text : {"", "\n\n", "# only a note", "\xef\xbb\xbf"}) {
        const auto [theme, problems] = readThemeText(text);
        CHECK(problems.empty());
        CHECK_EQUAL(theme.left, noColor);
        CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBarLeft), noColor);
        CHECK_EQUAL(theme.radius, int32_t{OwnTheme::notSet});
        CHECK_EQUAL(theme.titleFont, int32_t{OwnTheme::notSet});
    }
}

TEST(saysWhatIsWrongInATheme) {
    /* As an editor on Windows writes it. */
    const auto [theme, problems] = readThemeText("\xef\xbb\xbfleft = \"#111111\"\r\n"
                                                 "blink = true\r\n"
                                                 "right = \"red\"\r\n"
                                                 "corner_radius = \"5\"\r\n"
                                                 "bar_opacity = 250\r\n"
                                                 "title_font = \"Comic\"\r\n"
                                                 "[colours]\r\n"
                                                 " = 5\r\n"
                                                 "text = #333333\r\n"
                                                 "left = \"#222222\"\r\n"
                                                 "titles = red\r\n"
                                                 "values = \"#444444\r\n"
                                                 "icons = \"#444444\" \"#555555\"\r\n"
                                                 "Options = \"#444444\"\r\n"
                                                 "option_font =\r\n");
    const std::vector<std::string> expected = {
        "line 2: \"blink\" is not known",
        "line 3: \"red\" is not a colour like #E8705A",
        "line 4: \"5\" is not a whole number without quotes",
        "line 5: \"250\" is too low or too high, so the nearest number is used",
        "line 6: \"Comic\" is not one of the fonts",
        "line 7: \"[colours]\" is not like \"name = value\"",
        "line 8: \"\" is not known",
        "line 9: \"#333333\" needs quotes, such as \"#E8705A\"",
        "line 10: \"left\" is there already",
        "line 11: \"red\" needs quotes, such as \"#E8705A\"",
        "line 12: \"\"#444444\" needs quotes, such as \"#E8705A\"",
        "line 13: \"\"#444444\" \"#555555\"\" needs quotes, such as \"#E8705A\"",
        "line 14: \"Options\" is not known",
        "line 15: \"\" needs quotes, such as \"#E8705A\"",
    };
    CHECK_EQUAL(problems.size(), expected.size());
    for (size_t i = 0; i < std::min(problems.size(), expected.size()); i++) {
        CHECK_EQUAL(problems[i], expected[i]);
    }
    CHECK_EQUAL(theme.left, 0x111111U);
    CHECK_EQUAL(theme.right, noColor);
    CHECK_EQUAL(theme.text, noColor);
    CHECK_EQUAL(theme.barOpacity, 100);
}

TEST(survivesAThemeOfNoise) {
    std::string noise;
    uint32_t number = 1;
    for (int32_t i = 0; i < 20000; i++) {
        number = (number * 1103515245U) + 12345U;
        noise += static_cast<char>(number >> 16U);
    }
    CHECK(!readThemeText(noise).problems.empty());
    CHECK_EQUAL(readThemeText(noise + "\nleft = \"#010203\"").theme.left, 0x010203U);
}

TEST(listsTheThemesInTheirFolders) {
    const Player player;
    player.add("beach", "theme.toml", "left = \"#000001\"");
    player.add("Anna", "Theme.TOML", "left = \"#000002\"");
    player.add("Pictures only", "header.png", "");
    player.add("empty");
    player.add(".hidden", "theme.toml", "");
    player.add(" space", "theme.toml", "");
    player.add(std::string(OwnTheme::nameSize, 'x'), "theme.toml", "");
    player.add("huge", "theme.toml", "left = \"#000003\"\n" + std::string(100000, '#'));
    std::filesystem::create_directories(player.folder.path("odd/theme.toml"));
    player.folder.write("readme.txt", "");
    readThemes(player.folder.path(), *player.box);
    CHECK_EQUAL(player.box->count, 5);
    CHECK_EQUAL(player.box->themes[0].name, "Anna");
    CHECK_EQUAL(player.box->themes[0].left, 2U);
    CHECK_EQUAL(player.box->themes[1].name, "beach");
    CHECK_EQUAL(player.box->themes[1].left, 1U);
    CHECK_EQUAL(player.box->themes[2].name, "huge");
    CHECK_EQUAL(player.box->themes[2].left, noColor);
    CHECK_EQUAL(player.box->themes[3].name, "odd");
    CHECK_EQUAL(player.box->themes[4].name, "Pictures only");
}

TEST(makesTheFolderAndTakesOnlySoMany) {
    const Player player;
    const std::string folder = player.folder.path("themes");
    readThemes(folder, *player.box);
    CHECK_EQUAL(player.box->count, 0);
    CHECK(std::filesystem::is_directory(folder));
    for (int32_t i = 10; i < 30; i++) {
        player.add("themes/" + std::to_string(i), "theme.toml", "");
    }
    readThemes(folder, *player.box);
    CHECK_EQUAL(player.box->count, int32_t{ThemeBox::most});
    CHECK_EQUAL(player.box->themes[ThemeBox::most - 1].name, "25");
}

TEST(givesThePicturesOfTheChosenTheme) {
    Player player;
    player.add("a", "header.png", pictureOf(403, 109, {10, 20, 30, 255}));
    player.add("a", "FOOTER.png", pictureOf(1000, 10, {40, 50, 60, 0}));
    player.add("a", "theme.toml", "background = \"#070809\"");
    player.add("b", "header.png", pictureOf(806, 218, {1, 2, 3, 255}));
    player.add("b", "footer.png", "no picture");
    readThemes(player.folder.path(), *player.box);
    player.pictures.poll();
    CHECK_EQUAL(player.box->answer.wanted, 0U);

    const ThemeBox::Answer &answer = player.ask(0);
    CHECK_EQUAL(answer.wanted, player.box->wanted);
    CHECK(answer.hasHeader != 0 && answer.hasFooter != 0);
    CHECK_EQUAL(player.box->header[0], 10);
    CHECK_EQUAL(std::end(player.box->header)[-1], 30);
    CHECK_EQUAL(player.box->footer[0], 7); /* nothing but the background */
    CHECK_EQUAL(std::end(player.box->footer)[-1], 9);

    player.ask(1);
    CHECK(answer.hasHeader != 0 && answer.hasFooter == 0);
    CHECK_EQUAL(std::end(player.box->header)[-1], 3);

    /* Its files went in the meantime. */
    std::filesystem::remove_all(player.folder.path("b"));
    player.ask(1);
    CHECK_EQUAL(answer.wanted, player.box->wanted);
    CHECK(answer.hasHeader == 0 && answer.hasFooter == 0);
}

TEST(refusesAFileThatIsTooLarge) {
    Player player;
    const std::string picture = pictureOf(806, 218, {1, 2, 3, 255});
    player.add("a", "header.png", picture + std::string(0x800000, '\0'));
    player.add("a", "footer.png", picture);
    readThemes(player.folder.path(), *player.box);
    const ThemeBox::Answer &answer = player.ask(0);
    CHECK(answer.hasHeader == 0 && answer.hasFooter != 0);

    /* A place that is no theme. */
    player.ask(ThemeBox::most);
    CHECK(answer.wanted != player.box->wanted);
}
