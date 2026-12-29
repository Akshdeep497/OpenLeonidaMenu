#include "core/themes.hpp"

#include "core/atomic.hpp"
#include "core/theme_box.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t mostNames = 128;
constexpr char folder[] = "themes/"; /* before a saved name, which could be a number too */
constexpr size_t folderLength = sizeof folder - 1;
constexpr char missingNote[] = " (missing)";

int32_t builtIns; /* how many of the names are those of the menu */
int32_t owns;     /* and of the player, after them */

/* The theme that was saved, when it is not on the console any more. It is the last one of the list. */
char missingName[OwnTheme::nameSize];
char missingLabel[sizeof missingName + sizeof missingNote];

uint32_t askedPlace; /* of the theme whose pictures were asked for last + 1 */
uint32_t requests;
Art art;

ThemeBox &box() {
    return host()->shared->themes;
}

/* nullptr for a theme of the menu, and for one that is missing. */
const OwnTheme *ownTheme(int32_t place) {
    const int32_t own = place - builtIns;
    return own >= 0 && own < owns ? &box().themes[own] : nullptr;
}

void writeTheme(TextWriter &out, int32_t place) {
    if (place < builtIns) {
        out.append(place);
        return;
    }
    const OwnTheme *const own = ownTheme(place);
    out.append(folder, own ? own->name : missingName);
}

void readTheme(const char *text, size_t length, int32_t &place) {
    if (length <= folderLength || !sameBytes(text, folder, folderLength)) {
        int64_t number = 0;
        if (parseInteger(text, length, number) && number >= 0 && number < builtIns) {
            place = static_cast<int32_t>(number);
        }
        return;
    }
    copyText(missingName, sizeof missingName, text + folderLength, length - folderLength);
    for (int32_t own = 0; own < owns; own++) {
        if (sameText(box().themes[own].name, missingName)) {
            place = builtIns + own;
            return;
        }
    }
    TextWriter(missingLabel).append(missingName, missingNote);
    place = builtIns + owns;
    themeNames[place] = missingLabel;
    log("[ol] the chosen theme is not on the console");
}

/* The number of a request and a bit for the footer. */
uint32_t artNumber(uint32_t wanted, bool isFooter) {
    return ((wanted >> ThemeBox::placeBits) << 1U) | (isFooter ? 1U : 0U);
}

} // namespace

const char *themeNames[mostNames];

const ChoiceText themeText = {.write = writeTheme, .read = readTheme};

void resetThemes() {
    constexpr int32_t others = 2; /* the missing one, and the end of the list */
    for (const char *&name : themeNames) {
        name = nullptr;
    }
    const Names names = accentNames;
    builtIns = clamp(names.size(), 0, mostNames - others);
    owns = clamp(box().count, 0, clamp(mostNames - others - builtIns, 0, ThemeBox::most));
    for (int32_t i = 0; i < builtIns; i++) {
        themeNames[i] = names[i];
    }
    for (int32_t i = 0; i < owns; i++) {
        themeNames[builtIns + i] = box().themes[i].name;
    }
    askedPlace = 0;
    requests = 0;
    art = {};
}

Accent accentAt(int32_t place) {
    if (place < builtIns) {
        return accents[place];
    }
    Accent accent = accents[0];
    if (const OwnTheme *const own = ownTheme(place)) {
        const auto use = [](uint32_t &color, uint32_t wanted) { color = wanted != noColor ? wanted : color; };
        use(accent.left, own->left);
        use(accent.right, own->right);
        use(accent.text, own->text);
    }
    return accent;
}

uint32_t specialColor(const Theme &theme, ColoredPart part) {
    const auto index = static_cast<int32_t>(part);
    const OwnTheme *const own = ownTheme(theme.accent);
    return theme.colors[index] == noColor && own ? own->colors[index] : theme.colors[index];
}

Theme shownTheme() {
    Theme theme = config.theme;
    const OwnTheme *const own = ownTheme(theme.accent);
    if (!own) {
        return theme;
    }
    for (int32_t i = 0; i < coloredPartCount; i++) {
        theme.colors[i] = specialColor(theme, static_cast<ColoredPart>(i));
    }
    const auto use = [](int32_t &value, int32_t normal, int32_t wanted) {
        value = value == normal && wanted != OwnTheme::notSet ? wanted : value;
    };
    use(theme.barOpacity, layout::barOpacity.initial, own->barOpacity);
    use(theme.backgroundOpacity, layout::backgroundOpacity.initial, own->backgroundOpacity);
    use(theme.radius, layout::radius.initial, own->radius);
    use(theme.titleFont, 0, own->titleFont);
    use(theme.rowFont, 0, own->rowFont);
    return theme;
}

/* Until the loader answers, the pictures of before stay. */
void updateArt() {
    constexpr uint32_t mostRequests = 0xffff;
    const OwnTheme *const own = ownTheme(config.theme.accent);
    if (!own) {
        art = {};
        return;
    }
    const auto place = static_cast<uint32_t>(own - box().themes) + 1;
    if (place != askedPlace) {
        askedPlace = place;
        requests = (requests % mostRequests) + 1;
        __atomic_store_n(&box().wanted, (requests << ThemeBox::placeBits) | place, __ATOMIC_RELEASE);
    }
    const uint32_t wanted = box().wanted;
    if (__atomic_load_n(&box().answer.wanted, __ATOMIC_ACQUIRE) == wanted) {
        const ThemeBox::Answer &answer = box().answer;
        art = {
            .header = answer.hasHeader != 0 ? artNumber(wanted, false) : 0,
            .footer = answer.hasFooter != 0 ? artNumber(wanted, true) : 0,
        };
    }
}

Art currentArt() {
    return art;
}

/* A new one for each request, as the game may keep an image by its URL. */
NumberedUrl artUrl(uint32_t number) {
    constexpr int32_t first = 1870000000;
    return {"img://0/", first + static_cast<int32_t>(number)};
}

Picture artAt(const char *url) {
    const uint32_t wanted = __atomic_load_n(&box().wanted, __ATOMIC_ACQUIRE);
    if (wanted == 0 || __atomic_load_n(&box().answer.wanted, __ATOMIC_ACQUIRE) != wanted) {
        return {};
    }
    if (box().answer.hasHeader != 0 && sameText(url, artUrl(artNumber(wanted, false)).text())) {
        return {
            .data = box().header,
            .width = ThemeBox::pictureWidth,
            .height = ThemeBox::headerHeight,
            .format = Picture::Format::Rgb,
        };
    }
    if (box().answer.hasFooter != 0 && sameText(url, artUrl(artNumber(wanted, true)).text())) {
        return {
            .data = box().footer,
            .width = ThemeBox::pictureWidth,
            .height = ThemeBox::footerHeight,
            .format = Picture::Format::Rgb,
        };
    }
    return {};
}

} // namespace ol
