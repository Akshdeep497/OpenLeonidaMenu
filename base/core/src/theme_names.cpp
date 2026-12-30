#include "ol/overlay.hpp"
#include "ol/theme.hpp"

namespace ol {

const char *const coloredPartNames[] = {
    "Title bar",
    "Title",
    "Selected row, left",
    "Selected row, right",
    "Selected row, edge",
    "Selected row: text",
    "Selected row: value",
    "Selected row: controls",
    "Background",
    "Options",
    "Values",
    "Controls",
    "Icons",
    "Headings",
    "Lines beside headings",
    "Disabled rows",
    "Button bar",
    "Button bar: text",
    "Explanation",
    "Explanation: text",
    "Messages",
    "Border and lines",
    nullptr,
};
const char *const fontNames[] = {
    "Of the theme", "Condensed", "Regular",  "Bold",        "Sans",  "Sans bold",
    "Book",         "Machine",   "Headline", "Handwriting", nullptr,
};

static_assert(count(coloredPartNames) == coloredPartCount + 1, "every part needs a name");
static_assert(count(fontNames) == static_cast<int32_t>(TextFont::Handwriting) + 3, "every font needs a name");

} // namespace ol
