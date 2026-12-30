#include "ol_loader/theme_text.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <optional>
#include <span>

#include "ol/overlay.hpp"
#include "ol/text.hpp"

namespace ol::loader {

namespace {

constexpr std::string_view blanks = " \t\r";

std::string_view trimmed(std::string_view text) {
    const size_t start = text.find_first_not_of(blanks);
    return start == std::string_view::npos ? std::string_view{}
                                           : text.substr(start, text.find_last_not_of(blanks) - start + 1);
}

/* The place of a name in a list, or nothing. */
std::optional<int32_t> placeOf(std::string_view name, std::span<const std::string_view> names) {
    const auto place = std::ranges::find(names, name);
    return place != names.end() ? std::optional(static_cast<int32_t>(place - names.begin())) : std::nullopt;
}

/* The names in the file are not those in the menu, which may change. */
constexpr std::string_view partNames[] = {
    "title_bar",
    "title",
    "selected_row_left",
    "selected_row_right",
    "selected_row_edge",
    "selected_text",
    "selected_values",
    "selected_controls",
    "background",
    "options",
    "values",
    "controls",
    "icons",
    "headings",
    "heading_lines",
    "disabled",
    "button_bar",
    "button_text",
    "explanation",
    "explanation_text",
    "messages",
    "border",
};
static_assert(std::size(partNames) == coloredPartCount, "every part needs a name");

constexpr std::string_view fonts[] = {
    "condensed", "regular", "bold", "sans", "sans_bold", "book", "machine", "headline", "handwriting",
};
static_assert(std::size(fonts) == static_cast<size_t>(TextFont::Handwriting) + 1, "every font needs a name");

constexpr std::string_view controlShapes[] = {"straight", "round"};
constexpr std::string_view selectionShapes[] = {"full", "rounded", "pill"};

/* The setting of the menu goes one step lower, for what the theme says. */
constexpr IntRange borderRange = {.min = 0, .max = layout::border.max};
constexpr IntRange opacityRange = {.min = 0, .max = layout::backgroundOpacity.max};
constexpr IntRange radiusRange = {.min = 0, .max = layout::radius.max};
constexpr IntRange headerRange = {.min = 70, .max = layout::header.max};

struct Value {
    std::string_view text; /* without its quotes */
    bool hasQuotes;
};

/* Nothing when it is neither a text in quotes nor anything else before a comment. */
std::optional<Value> valueIn(std::string_view text) {
    if (!text.starts_with('"') && !text.starts_with('\'')) {
        const std::string_view plain = trimmed(text.substr(0, text.find('#')));
        return plain.empty() ? std::nullopt : std::optional(Value{.text = plain, .hasQuotes = false});
    }
    const size_t end = text.find(text.front(), 1);
    if (end == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view rest = trimmed(text.substr(end + 1));
    return rest.empty() || rest.starts_with('#')
               ? std::optional(Value{.text = text.substr(1, end - 1), .hasQuotes = true})
               : std::nullopt;
}

/* As #RRGGBB. */
std::optional<uint32_t> colorIn(std::string_view text) {
    constexpr size_t length = 7;
    if (text.size() != length || !text.starts_with('#') || !std::ranges::all_of(text.substr(1), [](char digit) {
            return std::isxdigit(static_cast<uint8_t>(digit)) != 0;
        })) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(std::stoul(std::string(text.substr(1)), nullptr, 16));
}

/* What else a line of the file can say. */
struct Key {
    std::string_view name;
    int32_t OwnTheme::*number;
    const IntRange *range = nullptr;                /* for a number */
    std::span<const std::string_view> choices = {}; /* or else the words to choose from */
};

constexpr Key keys[] = {
    {.name = "header_height", .number = &OwnTheme::headerHeight, .range = &headerRange},
    {.name = "background_opacity", .number = &OwnTheme::backgroundOpacity, .range = &opacityRange},
    {.name = "corner_radius", .number = &OwnTheme::radius, .range = &radiusRange},
    {.name = "border_width", .number = &OwnTheme::border, .range = &borderRange},
    {.name = "inner_line_width", .number = &OwnTheme::innerLines, .range = &borderRange},
    {.name = "title_font", .number = &OwnTheme::titleFont, .choices = fonts},
    {.name = "option_font", .number = &OwnTheme::rowFont, .choices = fonts},
    {.name = "control_shape", .number = &OwnTheme::controls, .choices = controlShapes},
    {.name = "selected_row_shape", .number = &OwnTheme::selection, .choices = selectionShapes},
};

constexpr const char *noQuotesProblem = "needs quotes, such as \"#E8705A\"";

/* Each returns the problem, or nullptr. */
const char *readColor(const Value &value, uint32_t &out) {
    const std::optional<uint32_t> color = colorIn(value.text);
    out = color && value.hasQuotes ? *color : out;
    if (!value.hasQuotes) {
        return noQuotesProblem;
    }
    return color ? nullptr : "is not a colour like #E8705A";
}

const char *readNumber(const Value &value, const IntRange &range, int32_t &out) {
    int64_t number = 0;
    if (value.hasQuotes || !parseInteger(value.text.data(), value.text.size(), number)) {
        return "is not a whole number without quotes";
    }
    out = static_cast<int32_t>(clamp<int64_t>(number, range.min, range.max));
    return out == number ? nullptr : "is too low or too high, so the nearest number is used";
}

const char *readChoice(const Value &value, std::span<const std::string_view> choices, int32_t &out) {
    if (!value.hasQuotes) {
        return noQuotesProblem;
    }
    const std::optional<int32_t> place = placeOf(value.text, choices);
    out = place.value_or(out);
    return place ? nullptr : "is not one of the words that can stand here";
}

const char *readValue(const Key &key, const Value &value, OwnTheme &theme) {
    return key.range ? readNumber(value, *key.range, theme.*key.number)
                     : readChoice(value, key.choices, theme.*key.number);
}

/* As much of it as a line of the log should have. */
std::string quoted(std::string_view text) {
    char part[40];
    copyText(part, sizeof part, text.data(), text.size());
    return '"' + std::string(part) + '"';
}

/* Returns the problem, or nothing. */
std::string readLine(std::string_view line, OwnTheme &theme, std::vector<std::string_view> &known) {
    const size_t sign = line.find('=');
    if (sign == std::string_view::npos) {
        return quoted(line) + " is not like \"name = value\"";
    }
    const std::string_view name = trimmed(line.substr(0, sign));
    const std::string_view text = trimmed(line.substr(sign + 1));
    const std::optional<int32_t> part = placeOf(name, partNames);
    const auto *const key = std::ranges::find(keys, name, &Key::name);
    if (!part && key == std::end(keys)) {
        return quoted(name) + " is not known";
    }
    if (std::ranges::find(known, name) != known.end()) {
        return quoted(name) + " is there already";
    }
    known.push_back(name);
    const std::optional<Value> value = valueIn(text);
    if (!value) {
        return quoted(text) + ' ' + noQuotesProblem;
    }
    const char *const problem = part ? readColor(*value, theme.colors[*part]) : readValue(*key, *value, theme);
    return problem ? quoted(value->text) + ' ' + problem : std::string();
}

} // namespace

ThemeText readThemeText(std::string_view text) {
    constexpr std::string_view mark = "\xef\xbb\xbf"; /* some editors put it at the start */
    ThemeText out = {
        .theme =
            {
                .headerHeight = OwnTheme::notSet,
                .backgroundOpacity = OwnTheme::notSet,
                .radius = OwnTheme::notSet,
                .border = OwnTheme::notSet,
                .innerLines = OwnTheme::notSet,
                .titleFont = OwnTheme::notSet,
                .rowFont = OwnTheme::notSet,
                .controls = OwnTheme::notSet,
                .selection = OwnTheme::notSet,
            },
    };
    std::ranges::fill(out.theme.colors, noColor);
    text.remove_prefix(text.starts_with(mark) ? mark.size() : 0);
    std::vector<std::string_view> known;
    for (int32_t number = 1; !text.empty(); number++) {
        const size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = trimmed(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        if (const std::string problem = readLine(line, out.theme, known); !problem.empty()) {
            out.problems.push_back("line " + std::to_string(number) + ": " + problem);
        }
    }
    return out;
}

std::vector<std::string_view> missingIn(const OwnTheme &theme) {
    std::vector<std::string_view> names;
    for (int32_t part = 0; part < coloredPartCount; part++) {
        if (theme.colors[part] == noColor) {
            names.push_back(partNames[part]);
        }
    }
    for (const Key &key : keys) {
        if (theme.*key.number == OwnTheme::notSet) {
            names.push_back(key.name);
        }
    }
    return names;
}

} // namespace ol::loader
