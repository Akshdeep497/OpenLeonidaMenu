#include "core/themes.hpp"

#include "core/atomic.hpp"
#include "core/theme_box.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t mostNames = 128;
constexpr char folder[] = "themes/"; /* before the saved name of a theme of the player */
constexpr size_t folderLength = sizeof folder - 1;
constexpr char missingNote[] = " (missing)";

int32_t owns; /* how many themes the player has */

/* The theme that was saved, when it is not on the console any more. It is the last one of the list. */
char missingName[OwnTheme::nameSize];
char missingLabel[sizeof missingName + sizeof missingNote];

uint32_t askedPlace; /* of the theme whose picture was asked for last + 1 */
uint32_t requests;
uint32_t header; /* the number of the picture */

/* In the order of ColoredPart. */
constexpr uint32_t Palette::*colorsByPart[] = {
    &Palette::titleBar,      &Palette::titleText,    &Palette::selectionLeft,  &Palette::selectionRight,
    &Palette::selectionMark, &Palette::selectedText, &Palette::selectedValues, &Palette::selectedControls,
    &Palette::background,    &Palette::rowText,      &Palette::valueText,      &Palette::controls,
    &Palette::icons,         &Palette::headingText,  &Palette::headingLines,   &Palette::quietText,
    &Palette::buttonBar,     &Palette::buttonText,   &Palette::explanationBar, &Palette::explanationText,
    &Palette::message,       &Palette::border,
};
static_assert(count(colorsByPart) == coloredPartCount, "every part needs its color");

ThemeBox &box() {
    return host()->shared->themes;
}

/* nullptr for a built-in theme, and for one that is missing. */
const OwnTheme *ownTheme(int32_t place) {
    const int32_t own = place - builtInThemes.size();
    return own >= 0 && own < owns ? &box().themes[own] : nullptr;
}

/* What the theme of a player leaves out is as in the first one. */
const BuiltInTheme &builtInTheme(int32_t place) {
    return builtInThemes[builtInThemes.contains(place) ? place : 0];
}

/* A number that the player chose, or that their theme says, or else that of the built-in one. */
int32_t firstSet(int32_t chosen, const OwnTheme *own, int32_t OwnTheme::*said, int32_t builtIn) {
    if (chosen >= 0) {
        return chosen;
    }
    return own && own->*said != OwnTheme::notSet ? own->*said : builtIn;
}

void writeTheme(TextWriter &out, int32_t place) {
    if (builtInThemes.contains(place)) {
        out.append(builtInThemes[place].name);
        return;
    }
    const OwnTheme *const own = ownTheme(place);
    out.append(folder, own ? own->name : missingName);
}

/* Copies a name of the settings, which has no end of its own. */
void copyName(char (&name)[OwnTheme::nameSize], const char *text, size_t length) {
    copyText(name, sizeof name, text, length);
}

void readTheme(const char *text, size_t length, int32_t &place) {
    if (length <= folderLength || !sameBytes(text, folder, folderLength)) {
        char name[OwnTheme::nameSize];
        copyName(name, text, length);
        for (int32_t i = 0; i < builtInThemes.size(); i++) {
            place = sameText(builtInThemes[i].name, name) ? i : place;
        }
        return;
    }
    copyName(missingName, text + folderLength, length - folderLength);
    for (int32_t own = 0; own < owns; own++) {
        if (sameText(box().themes[own].name, missingName)) {
            place = builtInThemes.size() + own;
            return;
        }
    }
    TextWriter(missingLabel).append(missingName, missingNote);
    place = builtInThemes.size() + owns;
    themeNames[place] = missingLabel;
    log("[ol] the chosen theme is not on the console");
}

/* The built-in pictures have the first numbers, in the order of the host. */
constexpr uint32_t firstRequest = Host::mostHeaders + 1;

uint32_t headerOf(const BuiltInTheme &theme) {
    uint32_t first = 1;
    for (int32_t i = 0; i < Host::mostHeaders; i++) {
        const char *const name = host()->headers[i].name;
        const uint32_t number = static_cast<uint32_t>(i) + 1;
        if (sameText(name, theme.name)) {
            return number;
        }
        first = sameText(name, builtInThemes[0].name) ? number : first;
    }
    return first;
}

/* A new one for each request, as the game may keep an image by its URL. */
uint32_t headerOfRequest(uint32_t wanted) {
    return firstRequest + (wanted >> ThemeBox::placeBits);
}

} // namespace

const char *themeNames[mostNames];

const ChoiceText themeText = {.write = writeTheme, .read = readTheme};

void resetThemes() {
    constexpr int32_t others = 2; /* the missing one, and the end of the list */
    for (const char *&name : themeNames) {
        name = nullptr;
    }
    const int32_t builtIns = builtInThemes.size();
    owns = clamp(box().count, 0, clamp(mostNames - others - builtIns, 0, ThemeBox::most));
    for (int32_t i = 0; i < builtIns; i++) {
        themeNames[i] = builtInThemes[i].name;
    }
    for (int32_t i = 0; i < owns; i++) {
        themeNames[builtIns + i] = box().themes[i].name;
    }
    askedPlace = 0;
    requests = 0;
    header = headerOf(builtInTheme(0));
}

uint32_t colorOf(const Theme &theme, ColoredPart part) {
    const auto index = static_cast<int32_t>(part);
    if (theme.colors[index] != noColor) {
        return theme.colors[index];
    }
    const OwnTheme *const own = ownTheme(theme.accent);
    return own && own->colors[index] != noColor ? own->colors[index]
                                                : builtInTheme(theme.accent).look.colors.*colorsByPart[index];
}

int32_t headerHeightOf(const Theme &theme) {
    const int32_t chosen = theme.header == layout::header.initial ? OwnTheme::notSet : theme.header;
    return firstSet(chosen, ownTheme(theme.accent), &OwnTheme::headerHeight,
                    builtInTheme(theme.accent).look.headerHeight);
}

int32_t radiusOf(const Theme &theme) {
    return firstSet(theme.radius, ownTheme(theme.accent), &OwnTheme::radius, builtInTheme(theme.accent).look.radius);
}

int32_t borderOf(const Theme &theme) {
    return firstSet(theme.border, ownTheme(theme.accent), &OwnTheme::border, builtInTheme(theme.accent).look.border);
}

int32_t innerLinesOf(const Theme &theme) {
    return firstSet(theme.innerLines, ownTheme(theme.accent), &OwnTheme::innerLines,
                    builtInTheme(theme.accent).look.innerLines);
}

int32_t backgroundOpacityOf(const Theme &theme) {
    return firstSet(theme.backgroundOpacity, ownTheme(theme.accent), &OwnTheme::backgroundOpacity,
                    builtInTheme(theme.accent).look.backgroundOpacity);
}

/* The names of the fonts start with that of the theme. */
TextFont titleFontOf(const Theme &theme) {
    const TextFont font = builtInTheme(theme.accent).look.titleFont;
    return static_cast<TextFont>(
        firstSet(theme.titleFont - 1, ownTheme(theme.accent), &OwnTheme::titleFont, static_cast<int32_t>(font)));
}

TextFont rowFontOf(const Theme &theme) {
    const TextFont font = builtInTheme(theme.accent).look.rowFont;
    return static_cast<TextFont>(
        firstSet(theme.rowFont - 1, ownTheme(theme.accent), &OwnTheme::rowFont, static_cast<int32_t>(font)));
}

ControlShape controlShapeOf(const Theme &theme) {
    const ControlShape shape = builtInTheme(theme.accent).look.controls;
    return static_cast<ControlShape>(
        firstSet(OwnTheme::notSet, ownTheme(theme.accent), &OwnTheme::controls, static_cast<int32_t>(shape)));
}

SelectionShape selectionShapeOf(const Theme &theme) {
    const SelectionShape shape = builtInTheme(theme.accent).look.selection;
    return static_cast<SelectionShape>(
        firstSet(OwnTheme::notSet, ownTheme(theme.accent), &OwnTheme::selection, static_cast<int32_t>(shape)));
}

/* Until the loader answers, the picture of before stays. */
void updateHeader() {
    constexpr uint32_t mostRequests = 0xffff;
    const OwnTheme *const own = ownTheme(config.theme.accent);
    if (!own) {
        header = headerOf(builtInTheme(config.theme.accent));
        return;
    }
    const auto place = static_cast<uint32_t>(own - box().themes) + 1;
    if (place != askedPlace) {
        constexpr auto background = static_cast<int32_t>(ColoredPart::Background);
        const Look &look = builtInTheme(config.theme.accent).look;
        askedPlace = place;
        box().headerHeight = firstSet(OwnTheme::notSet, own, &OwnTheme::headerHeight, look.headerHeight);
        box().background = own->colors[background] != noColor ? own->colors[background] : look.colors.background;
        requests = (requests % mostRequests) + 1;
        __atomic_store_n(&box().wanted, (requests << ThemeBox::placeBits) | place, __ATOMIC_RELEASE);
    }
    const uint32_t wanted = box().wanted;
    if (__atomic_load_n(&box().answer.wanted, __ATOMIC_ACQUIRE) == wanted) {
        header = box().answer.hasHeader != 0 ? headerOfRequest(wanted) : headerOf(builtInTheme(0));
    }
}

uint32_t currentHeader() {
    return header;
}

NumberedUrl headerUrl(uint32_t number) {
    constexpr int32_t first = 1870000000;
    return {"img://0/", first + static_cast<int32_t>(number)};
}

Picture headerAt(const char *url) {
    for (int32_t i = 0; i < Host::mostHeaders; i++) {
        if (sameText(url, headerUrl(static_cast<uint32_t>(i) + 1).text())) {
            return host()->headers[i].picture;
        }
    }
    const uint32_t wanted = __atomic_load_n(&box().wanted, __ATOMIC_ACQUIRE);
    if (wanted == 0 || __atomic_load_n(&box().answer.wanted, __ATOMIC_ACQUIRE) != wanted ||
        box().answer.hasHeader == 0 || !sameText(url, headerUrl(headerOfRequest(wanted)).text())) {
        return {};
    }
    return {
        .data = box().header,
        .width = ThemeBox::headerWidth,
        .height = clamp(box().answer.headerLines, 1, ThemeBox::mostHeaderLines),
        .format = Picture::Format::Rgb,
    };
}

} // namespace ol
