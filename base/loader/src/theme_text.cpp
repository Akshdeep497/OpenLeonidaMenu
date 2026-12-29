#include "ol_loader/theme_text.hpp"

#include <algorithm>
#include <cctype>
#include <optional>

#include "ol/text.hpp"

namespace ol::loader {

namespace {

constexpr std::string_view blanks = " \t\r";

std::string_view trimmed(std::string_view text) {
    const size_t start = text.find_first_not_of(blanks);
    return start == std::string_view::npos ? std::string_view{}
                                           : text.substr(start, text.find_last_not_of(blanks) - start + 1);
}

/* A color starts with # too, so a comment behind a value needs a space before it. */
std::string_view withoutComment(std::string_view value) {
    for (size_t i = 1; i < value.size(); i++) {
        if (value[i] == '#' && blanks.find(value[i - 1]) != std::string_view::npos) {
            return trimmed(value.substr(0, i));
        }
    }
    return value;
}

/* Only the letters and digits, in lower case. */
std::string plain(std::string_view text) {
    std::string out;
    for (const char letter : text) {
        if (std::isalnum(static_cast<uint8_t>(letter)) != 0) {
            out += static_cast<char>(std::tolower(static_cast<uint8_t>(letter)));
        }
    }
    return out;
}

/* The place of a name in a list, or nothing. */
std::optional<int32_t> placeOf(std::string_view text, Names names) {
    const std::string wanted = plain(text);
    for (int32_t i = 0; i < names.size(); i++) {
        if (!wanted.empty() && plain(names[i]) == wanted) {
            return i;
        }
    }
    return std::nullopt;
}

/* As #RRGGBB, where the # may be missing. */
std::optional<uint32_t> colorIn(std::string_view text) {
    constexpr size_t digits = 6;
    text.remove_prefix(text.starts_with('#') ? 1 : 0);
    if (text.size() != digits ||
        !std::ranges::all_of(text, [](char digit) { return std::isxdigit(static_cast<uint8_t>(digit)) != 0; })) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(std::stoul(std::string(text), nullptr, 16));
}

/* What a line of the file can say. */
struct Key {
    enum class Kind : uint8_t { Color, Number, Font };

    std::string_view name;
    Kind kind;
    uint32_t OwnTheme::*color = nullptr;
    int32_t OwnTheme::*number = nullptr;
    const IntRange *range = nullptr;
};

constexpr Key keys[] = {
    {.name = "Left", .kind = Key::Kind::Color, .color = &OwnTheme::left},
    {.name = "Right", .kind = Key::Kind::Color, .color = &OwnTheme::right},
    {.name = "Text", .kind = Key::Kind::Color, .color = &OwnTheme::text},
    {.name = "Bar opacity", .kind = Key::Kind::Number, .number = &OwnTheme::barOpacity, .range = &layout::barOpacity},
    {.name = "Background opacity",
     .kind = Key::Kind::Number,
     .number = &OwnTheme::backgroundOpacity,
     .range = &layout::backgroundOpacity},
    {.name = "Corner radius", .kind = Key::Kind::Number, .number = &OwnTheme::radius, .range = &layout::radius},
    {.name = "Title font", .kind = Key::Kind::Font, .number = &OwnTheme::titleFont},
    {.name = "Option font", .kind = Key::Kind::Font, .number = &OwnTheme::rowFont},
};

constexpr const char *noColorProblem = "is not a colour like #E8705A";

/* Each returns the problem, or nullptr. */
const char *readColor(std::string_view value, uint32_t &out) {
    const std::optional<uint32_t> color = colorIn(value);
    out = color.value_or(out);
    return color ? nullptr : noColorProblem;
}

const char *readNumber(std::string_view value, const IntRange &range, int32_t &out) {
    const std::string_view digits = trimmed(value.substr(0, value.find('%')));
    int64_t number = 0;
    if (!parseInteger(digits.data(), digits.size(), number)) {
        return "is not a whole number";
    }
    out = static_cast<int32_t>(clamp<int64_t>(number, range.min, range.max));
    return out == number ? nullptr : "is too low or too high, so the nearest number is used";
}

const char *readFont(std::string_view value, int32_t &out) {
    const std::optional<int32_t> font = placeOf(value, fontNames);
    out = font.value_or(out);
    return font ? nullptr : "is not one of the fonts of the menu";
}

const char *readValue(const Key &key, std::string_view value, OwnTheme &theme) {
    switch (key.kind) {
    case Key::Kind::Color:
        return readColor(value, theme.*key.color);
    case Key::Kind::Number:
        return readNumber(value, *key.range, theme.*key.number);
    case Key::Kind::Font:
        return readFont(value, theme.*key.number);
    }
    return nullptr;
}

const char *readLine(std::string_view name, std::string_view value, OwnTheme &theme) {
    if (const std::optional<int32_t> part = placeOf(name, coloredPartNames)) {
        return readColor(value, theme.colors[*part]);
    }
    const auto *const key =
        std::ranges::find_if(keys, [name](const Key &each) { return plain(each.name) == plain(name); });
    return key != std::end(keys) ? readValue(*key, value, theme) : "is not known";
}

/* As much of it as a line of the log should have. */
std::string quoted(std::string_view text) {
    char part[40];
    copyText(part, sizeof part, text.data(), text.size());
    return '"' + std::string(part) + '"';
}

} // namespace

ThemeText readThemeText(std::string_view text) {
    constexpr std::string_view mark = "\xef\xbb\xbf"; /* some editors put it at the start */
    ThemeText out = {
        .theme =
            {
                .left = noColor,
                .right = noColor,
                .text = noColor,
                .barOpacity = OwnTheme::notSet,
                .backgroundOpacity = OwnTheme::notSet,
                .radius = OwnTheme::notSet,
                .titleFont = OwnTheme::notSet,
                .rowFont = OwnTheme::notSet,
            },
    };
    std::ranges::fill(out.theme.colors, noColor);
    text.remove_prefix(text.starts_with(mark) ? mark.size() : 0);
    for (int32_t number = 1; !text.empty(); number++) {
        const size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = trimmed(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        const std::string start = "line " + std::to_string(number) + ": ";
        const size_t sign = line.find('=');
        if (sign == std::string_view::npos) {
            out.problems.push_back(start + quoted(line) + " is not like \"key = value\"");
            continue;
        }
        const std::string_view name = trimmed(line.substr(0, sign));
        const std::string_view value = withoutComment(trimmed(line.substr(sign + 1)));
        if (const char *const problem = readLine(name, value, out.theme)) {
            const bool isOfName = std::string_view(problem) == "is not known";
            out.problems.push_back(start + quoted(isOfName ? name : value) + ' ' + problem);
        }
    }
    return out;
}

} // namespace ol::loader
