#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "core/themes.hpp"
#include "ol/overlay.hpp"
#include "ol/theme.hpp"

using namespace ol;

namespace {

/* The menu of the tests has three themes of its own. */
constexpr int32_t firstOwn = 3;

ThemeBox &box() {
    return test::game.host.shared->themes;
}

/* What the loader does. */
void answer(bool hasHeader) {
    box().answer = {
        .hasHeader = hasHeader ? 1U : 0U,
        .headerLines = ThemeBox::mostHeaderLines,
        .wanted = box().wanted,
    };
}

/* Changes a setting, so that the menu saves all of them. */
std::string savedSettings() {
    config.search = !config.search;
    test::openMenu();
    test::press(test::openCombo);
    return test::game.saved;
}

} // namespace

TEST(listsOwnThemesBehindTheOthers) {
    test::start();
    CHECK_EQUAL(Names(themeNames).size(), firstOwn);
    CHECK_EQUAL(themeNames[2], "Blue");

    const OwnTheme themes[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(nullptr, themes);
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(themeNames[firstOwn], "Beach");
    CHECK_EQUAL(themeNames[firstOwn + 1], "Night");
    CHECK_EQUAL(config.theme.accent, 0);
}

TEST(remembersAnOwnThemeByItsName) {
    const OwnTheme before[] = {test::ownTheme("Beach"), test::ownTheme("Night = 1")};
    const OwnTheme after[] = {test::ownTheme("Another"), test::ownTheme("Beach"), test::ownTheme("Night = 1")};
    test::start("theme=Blue\n", before);
    CHECK_EQUAL(config.theme.accent, 2);
    config.theme.accent = firstOwn + 1;
    const std::string saved = savedSettings();
    CHECK(saved.find("theme=themes/Night = 1\n") != std::string::npos);

    test::start(saved.c_str(), after);
    CHECK_EQUAL(config.theme.accent, firstOwn + 2);
    config.theme.accent = 1;
    CHECK(savedSettings().find("theme=Green\n") != std::string::npos);
}

TEST(keepsAChosenThemeThatIsGone) {
    const OwnTheme others[] = {test::ownTheme("Beach")};
    test::start("theme=themes/Night\n", others);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night (missing)");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0xFF0000U);
    CHECK_EQUAL(radiusOf(config.theme), 15);
    const std::string saved = savedSettings();
    CHECK(saved.find("theme=themes/Night\n") != std::string::npos);
    CHECK_EQUAL(box().wanted, 0U);

    /* It comes back with its folder. */
    const OwnTheme all[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(saved.c_str(), all);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
}

TEST(ignoresThemesThatCannotBe) {
    const OwnTheme themes[] = {test::ownTheme("Beach")};
    for (const char *settings : {"theme=3\n", "theme=Pink\n", "theme=Beach\n", "theme=themes/\n", "theme=\n"}) {
        test::start(settings, themes);
        CHECK_EQUAL(config.theme.accent, 0);
        CHECK_EQUAL(Names(themeNames).size(), firstOwn + 1);
    }
    test::start(("theme=themes/" + std::string(300, 'x') + "\n").c_str(), themes);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0xFF0000U);
}

TEST(anOwnThemeGivesOnlyWhatItSays) {
    OwnTheme themes[] = {test::ownTheme("Beach")};
    themes[0].colors[static_cast<int32_t>(ColoredPart::TitleBar)] = 0x112233;
    themes[0].colors[static_cast<int32_t>(ColoredPart::Icons)] = 0x778899;
    themes[0].radius = 0;
    themes[0].border = 3;
    themes[0].titleFont = static_cast<int32_t>(TextFont::Machine);
    themes[0].controls = static_cast<int32_t>(ControlShape::Straight);
    test::start("theme=themes/Beach\n", themes);
    const Theme &theme = config.theme;
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBar), 0x112233U);
    CHECK_EQUAL(colorOf(theme, ColoredPart::SelectionRight), 0x800000U); /* as in the first theme */
    CHECK_EQUAL(colorOf(theme, ColoredPart::Icons), 0x778899U);
    CHECK_EQUAL(radiusOf(theme), 0);
    CHECK_EQUAL(borderOf(theme), 3);
    CHECK_EQUAL(innerLinesOf(theme), 0);
    CHECK_EQUAL(headerHeightOf(theme), 190);
    CHECK_EQUAL(backgroundOpacityOf(theme), 90);
    CHECK(titleFontOf(theme) == TextFont::Machine);
    CHECK(rowFontOf(theme) == TextFont::Condensed);
    CHECK(controlShapeOf(theme) == ControlShape::Straight);
    CHECK(selectionShapeOf(theme) == SelectionShape::Full);

    /* What the player set comes first, and stays theirs. */
    config.theme.radius = 20;
    config.theme.border = 0;
    config.theme.titleFont = static_cast<int32_t>(TextFont::Condensed) + 1;
    config.theme.colors[static_cast<int32_t>(ColoredPart::TitleBar)] = 0xABCDEF;
    CHECK_EQUAL(radiusOf(theme), 20);
    CHECK_EQUAL(borderOf(theme), 0);
    CHECK(titleFontOf(theme) == TextFont::Condensed);
    config.theme.accent = 1;
    CHECK_EQUAL(radiusOf(theme), 20);
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBar), 0xABCDEFU);
    CHECK_EQUAL(colorOf(theme, ColoredPart::SelectionLeft), 0x00FF00U);
    CHECK(controlShapeOf(theme) == ControlShape::Round);
}

TEST(everyThemeHasItsPicture) {
    test::start();
    test::openMenu();
    const uint32_t first = currentHeader();
    CHECK(headerAt(headerUrl(first).text()).data != nullptr);
    config.theme.accent = 1;
    test::frame();
    CHECK(currentHeader() != first);
    CHECK(headerAt(headerUrl(currentHeader()).text()).data != nullptr);
    CHECK_EQUAL(fakeGfx.url, headerUrl(currentHeader()).text());
    config.theme.accent = 2; /* has that of the first one */
    test::frame();
    CHECK_EQUAL(currentHeader(), first);
}

TEST(asksForAPictureThatFitsTheTheme) {
    OwnTheme themes[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    themes[1].headerHeight = 95;
    themes[1].colors[static_cast<int32_t>(ColoredPart::Background)] = 0x112233;
    test::start("theme=themes/Beach\n", themes);
    test::frame();
    CHECK_EQUAL(box().headerHeight, builtInThemes[0].look.headerHeight);
    CHECK_EQUAL(box().background, builtInThemes[0].look.colors.background);
    config.theme.accent = firstOwn + 1;
    test::frame();
    CHECK_EQUAL(box().headerHeight, 95);
    CHECK_EQUAL(box().background, 0x112233U);
}

TEST(showsAnOwnPictureOnceItIsThere) {
    const OwnTheme themes[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(nullptr, themes);
    test::openMenu();
    CHECK_EQUAL(box().wanted, 0U);
    const uint32_t builtIn = currentHeader();
    const int32_t loads = fakeGfx.loads;

    config.theme.accent = firstOwn;
    test::frames(3);
    const uint32_t wanted = box().wanted;
    CHECK_EQUAL(wanted & ThemeBox::placeMask, 1U);
    CHECK_EQUAL(currentHeader(), builtIn);
    CHECK_EQUAL(fakeGfx.loads, loads);
    answer(true);
    test::frame();
    const uint32_t beach = currentHeader();
    CHECK(beach != builtIn);
    CHECK_EQUAL(fakeGfx.loads, loads + 1);
    CHECK_EQUAL(fakeGfx.url, headerUrl(beach).text());
    CHECK(test::shows(">Main Page<")); /* the menu stays while the picture loads */
    test::frames(3);
    CHECK_EQUAL(box().wanted, wanted);

    /* The picture of before stays until the next answer, but nobody can ask for it any more. */
    CHECK_EQUAL(headerAt(headerUrl(beach).text()).height, int32_t{ThemeBox::mostHeaderLines});
    config.theme.accent = firstOwn + 1;
    test::frame();
    CHECK_EQUAL(box().wanted & ThemeBox::placeMask, 2U);
    CHECK_EQUAL(currentHeader(), beach);
    CHECK(!headerAt(headerUrl(beach).text()).data);
    answer(false); /* it has none */
    test::frame();
    CHECK_EQUAL(currentHeader(), builtIn);

    config.theme.accent = 1;
    test::frame();
    CHECK(currentHeader() != builtIn);
    CHECK(test::shows(">Main Page<"));
}
