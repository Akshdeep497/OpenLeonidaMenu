#include "ol/overlay.hpp"
#include "ol/theme.hpp"

/* The loader has these too, for the themes of the player. */

namespace ol {

const char *const coloredPartNames[] = {
    "Title bar, left",
    "Title bar, right",
    "Selected row, left",
    "Selected row, right",
    "Controls, left",
    "Controls, right",
    "Background",
    "Titles",
    "Headings",
    "Options",
    "Values",
    "Icons",
    nullptr,
};
const char *const fontNames[] = {
    "Condensed", "Regular", "Bold", "Sans", "Sans bold", "Book", "Machine", "Headline", "Handwriting", nullptr,
};

static_assert(count(coloredPartNames) == coloredPartCount + 1, "every part needs a name");
static_assert(count(fontNames) == static_cast<int32_t>(TextFont::Handwriting) + 2, "every font needs a name");

} // namespace ol
