#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Menu style", config.theme.style, menuStyleNames),
    Section("Size"),
    Number("Menu scale", config.theme.scale, layout::scale, "%"),
    Number("Menu width", config.theme.width, layout::width),
    Number("Max visible options", config.theme.rows, layout::rows),
    Number("Header height", config.theme.header, layout::header).shows(orOfTheme),
    Number("Row height", config.theme.row, layout::row).shows(orOfTheme),
    Number("Corner radius", config.theme.radius, layout::radius).shows(orOfTheme),
    Number("Border", config.theme.border, layout::border).shows(orOfTheme).about("The edge around the menu"),
    Number("Inner lines", config.theme.innerLines, layout::border)
        .shows(orOfTheme)
        .about("Under the header and above the button hints"),
    Section("Position"),
    Choice("Anchor", config.theme.anchor, anchorNames),
    Number("Horizontal offset", config.theme.offsetX, layout::offsetX),
    Number("Vertical offset", config.theme.offsetY, layout::offsetY),
    Section("Show"),
    Choice("Button hints", config.theme.hints, hintPlaceNames),
    Toggle("Header picture", config.theme.showsHeader),
    Toggle("Scroll bar", config.theme.showsScrollbar),
    Toggle("Icons on the rows", config.theme.showsIcons),
    Toggle("Pictures beside the menu", config.theme.showsPictures),
    Toggle("Explain the rows", config.theme.showsExplanations).about("Shows texts like this one"),
    Toggle("Smooth movement", config.theme.movesSmoothly).about("The selection, pages and switches glide into place"),
    Action("Reset layout", resetLayout),
};

} // namespace

const Page layoutPage = {.title = "Layout", .items = items};
