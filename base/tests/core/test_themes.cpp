#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "core/themes.hpp"
#include "ol/overlay.hpp"
#include "ol/theme.hpp"

#include <algorithm>

using namespace ol;

namespace {

/* The menu of the tests has three themes of its own. */
constexpr int32_t firstOwn = 3;

OwnTheme makeTheme(const char *name) {
    OwnTheme theme = {
        .left = noColor,
        .right = noColor,
        .text = noColor,
        .barOpacity = OwnTheme::notSet,
        .backgroundOpacity = OwnTheme::notSet,
        .radius = OwnTheme::notSet,
        .titleFont = OwnTheme::notSet,
        .rowFont = OwnTheme::notSet,
    };
    copyText(theme.name, name);
    std::ranges::fill(theme.colors, noColor);
    return theme;
}

ThemeBox &box() {
    return test::game.host.shared->themes;
}

/* What the loader does. */
void answer(bool hasHeader, bool hasFooter) {
    box().answer = {.hasHeader = hasHeader ? 1U : 0U, .hasFooter = hasFooter ? 1U : 0U, .wanted = box().wanted};
}

uint32_t shownColor(ColoredPart part) {
    return shownTheme().colors[static_cast<int32_t>(part)];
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

    const OwnTheme themes[] = {makeTheme("Beach"), makeTheme("Night")};
    test::start(nullptr, themes);
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(themeNames[firstOwn], "Beach");
    CHECK_EQUAL(themeNames[firstOwn + 1], "Night");
    CHECK_EQUAL(config.theme.accent, 0);
}

TEST(remembersAnOwnThemeByItsName) {
    const OwnTheme before[] = {makeTheme("Beach"), makeTheme("Night = 1")};
    const OwnTheme after[] = {makeTheme("Another"), makeTheme("Beach"), makeTheme("Night = 1")};
    test::start("accent=2\n", before);
    CHECK_EQUAL(config.theme.accent, 2); /* as every version saved it */
    config.theme.accent = firstOwn + 1;
    const std::string saved = savedSettings();
    CHECK(saved.find("accent=themes/Night = 1\n") != std::string::npos);

    test::start(saved.c_str(), after);
    CHECK_EQUAL(config.theme.accent, firstOwn + 2);
    config.theme.accent = 1;
    CHECK(savedSettings().find("accent=1\n") != std::string::npos);
}

TEST(keepsAChosenThemeThatIsGone) {
    const OwnTheme others[] = {makeTheme("Beach")};
    test::start("accent=themes/Night\n", others);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night (missing)");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), accents[0].left);
    CHECK_EQUAL(shownTheme().radius, layout::radius.initial);
    const std::string saved = savedSettings();
    CHECK(saved.find("accent=themes/Night\n") != std::string::npos);
    CHECK_EQUAL(box().wanted, 0U);

    /* It comes back with its folder. */
    const OwnTheme all[] = {makeTheme("Beach"), makeTheme("Night")};
    test::start(saved.c_str(), all);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
}

TEST(ignoresThemesThatCannotBe) {
    const OwnTheme themes[] = {makeTheme("Beach")};
    for (const char *settings : {"accent=3\n", "accent=-1\n", "accent=Beach\n", "accent=themes/\n", "accent=\n"}) {
        test::start(settings, themes);
        CHECK_EQUAL(config.theme.accent, 0);
        CHECK_EQUAL(Names(themeNames).size(), firstOwn + 1);
    }
    test::start(("accent=themes/" + std::string(300, 'x') + "\n").c_str(), themes);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), accents[0].left);
}

TEST(anOwnThemeGivesOnlyWhatItSays) {
    OwnTheme themes[] = {makeTheme("Beach")};
    themes[0].left = 0x112233;
    themes[0].colors[static_cast<int32_t>(ColoredPart::SelectionLeft)] = 0x445566;
    themes[0].colors[static_cast<int32_t>(ColoredPart::Icons)] = 0x778899;
    themes[0].radius = 0;
    themes[0].titleFont = static_cast<int32_t>(TextFont::Machine);
    test::start("accent=themes/Beach\n", themes);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::TitleBarLeft), 0x112233U);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::TitleBarRight), accents[0].right);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0x445566U);
    CHECK_EQUAL(shownColor(ColoredPart::Icons), 0x778899U);
    CHECK_EQUAL(shownColor(ColoredPart::RowText), noColor);
    CHECK_EQUAL(shownTheme().radius, 0);
    CHECK_EQUAL(shownTheme().titleFont, static_cast<int32_t>(TextFont::Machine));
    CHECK_EQUAL(shownTheme().rowFont, static_cast<int32_t>(TextFont::Condensed));
    CHECK_EQUAL(shownTheme().barOpacity, layout::barOpacity.initial);

    /* What the player set comes first, and stays theirs. */
    config.theme.radius = 20;
    config.theme.colors[static_cast<int32_t>(ColoredPart::SelectionLeft)] = 0xABCDEF;
    CHECK_EQUAL(shownTheme().radius, 20);
    CHECK_EQUAL(colorOf(shownTheme(), ColoredPart::SelectionLeft), 0xABCDEFU);
    config.theme.accent = 1;
    CHECK_EQUAL(shownTheme().radius, 20);
    CHECK_EQUAL(shownTheme().titleFont, static_cast<int32_t>(TextFont::Condensed));
    CHECK_EQUAL(colorOf(shownTheme(), ColoredPart::TitleBarLeft), accents[1].left);
}

TEST(showsThePicturesOnceTheyAreThere) {
    const OwnTheme themes[] = {makeTheme("Beach"), makeTheme("Night")};
    test::start(nullptr, themes);
    test::openMenu();
    CHECK_EQUAL(box().wanted, 0U);
    CHECK_EQUAL(currentArt().header, 0U);
    const int32_t loads = fakeGfx.loads;

    config.theme.accent = firstOwn;
    test::frames(3);
    const uint32_t first = box().wanted;
    CHECK_EQUAL(first & ThemeBox::placeMask, 1U);
    CHECK_EQUAL(currentArt().header, 0U);
    CHECK_EQUAL(fakeGfx.loads, loads);
    answer(true, false);
    test::frame();
    const Art art = currentArt();
    CHECK(art.header != 0);
    CHECK_EQUAL(art.footer, 0U);
    CHECK_EQUAL(fakeGfx.loads, loads + 1);
    CHECK_EQUAL(fakeGfx.url, artUrl(art.header).text());
    CHECK(test::shows(">Main Page<")); /* the menu stays while the picture loads */
    test::frames(3);
    CHECK_EQUAL(box().wanted, first);

    /* The picture of before stays until the next answer, but nobody can ask for it any more. */
    CHECK_EQUAL(artAt(artUrl(art.header).text()).height, int32_t{ThemeBox::headerHeight});
    config.theme.accent = firstOwn + 1;
    test::frame();
    CHECK_EQUAL(box().wanted & ThemeBox::placeMask, 2U);
    CHECK_EQUAL(currentArt().header, art.header);
    CHECK(!artAt(artUrl(art.header).text()).data);
    answer(true, true);
    test::frame();
    CHECK(currentArt().header != 0 && currentArt().header != art.header);
    CHECK(currentArt().footer != 0 && currentArt().footer != currentArt().header);
    const Picture footer = artAt(artUrl(currentArt().footer).text());
    CHECK(footer.data == box().footer);
    CHECK_EQUAL(footer.height, int32_t{ThemeBox::footerHeight});

    config.theme.accent = 1;
    test::frame();
    CHECK_EQUAL(currentArt().header, 0U);
    CHECK_EQUAL(currentArt().footer, 0U);
    CHECK(test::shows(">Main Page<"));
}
