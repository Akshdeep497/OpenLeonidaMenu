#include "ol/ol.hpp"

/* The themes to choose from. The first one is the default, and also what the themes of players start from. The settings
 * keep the name. */

namespace ol {

namespace {

/* Violet evening over the water, with a light selected row. */
constexpr Palette duskColors = {
    .titleBar = 0x3A1B3E,
    .titleText = 0xFFF5EE,
    .selectionLeft = 0xFFEFE2,
    .selectionRight = 0xFFEFE2,
    .selectionMark = 0xF0654A,
    .selectedText = 0x2A1024,
    .selectedValues = 0xA5331F,
    .selectedControls = 0xC2452F,
    .background = 0x180D1C,
    .rowText = 0xFFF5EE,
    .valueText = 0xFFCDB8,
    .controls = 0xF58A6C,
    .icons = 0xFFB59E,
    .headingText = 0xF2B3A4,
    .headingLines = 0x8A4660,
    .quietText = 0xB99FB2,
    .buttonBar = 0x3A1B3E,
    .buttonText = 0xEBDCE4,
    .explanationBar = 0x180D1C,
    .explanationText = 0xFFF5EE,
    .message = 0xF58A6C,
    .border = 0xF58A6C,
};

constexpr Look dusk = {
    .colors = duskColors,
    .backgroundOpacity = 92,
    .radius = 12,
};

/* With a low header and narrow letters. */
constexpr Look duskCompact = {
    .colors = duskColors,
    .headerHeight = 95,
    .backgroundOpacity = 94,
    .radius = 16,
    .titleFont = TextFont::Condensed,
    .rowFont = TextFont::Condensed,
    .controls = ControlShape::Round,
    .selection = SelectionShape::Rounded,
};

/* A light menu for a day at the beach. */
constexpr Look daylight = {
    .colors =
        {
            .titleBar = 0xFFDDC4,
            .titleText = 0x1C2838,
            .selectionLeft = 0xD2402E,
            .selectionRight = 0xB42C5C,
            .selectionMark = 0xD2402E,
            .selectedText = 0xFFFFFF,
            .selectedValues = 0xFFFFFF,
            .selectedControls = 0xFFFFFF,
            .background = 0xFFFAF2,
            .rowText = 0x1C2838,
            .valueText = 0xA8301F,
            .controls = 0xD2402E,
            .icons = 0xC23A28,
            .headingText = 0x8C4A2A,
            .headingLines = 0xE58A5E,
            .quietText = 0x7F776D,
            .buttonBar = 0x1C2838,
            .buttonText = 0xF4F6F8,
            .explanationBar = 0x1C2838,
            .explanationText = 0xF4F6F8,
            .message = 0xFFC94D,
            .border = 0xE58A5E,
        },
    .backgroundOpacity = 96,
    .radius = 14,
    .titleFont = TextFont::Condensed,
    .rowFont = TextFont::Condensed,
    .controls = ControlShape::Round,
};

/* Everything is round and pink. */
constexpr Look flamingo = {
    .colors =
        {
            .titleBar = 0x33222B,
            .titleText = 0xFFF4F6,
            .selectionLeft = 0xFF9DB4,
            .selectionRight = 0xFF9DB4,
            .selectionMark = 0xFF9DB4,
            .selectedText = 0x2A0D17,
            .selectedValues = 0x7A1235,
            .selectedControls = 0xA01D48,
            .background = 0x1B1419,
            .rowText = 0xFFF4F6,
            .valueText = 0xFFB3C4,
            .controls = 0xFF7F9D,
            .icons = 0xFFB3C4,
            .headingText = 0xFFB3C4,
            .headingLines = 0x8C4A60,
            .quietText = 0xAB9AA1,
            .buttonBar = 0x33222B,
            .buttonText = 0xE6DADF,
            .explanationBar = 0x1B1419,
            .explanationText = 0xFFF4F6,
            .message = 0xFF9DB4,
            .border = 0xFF7F9D,
        },
    .headerHeight = 170,
    .backgroundOpacity = 93,
    .radius = 22,
    .controls = ControlShape::Round,
    .selection = SelectionShape::Pill,
};

/* The swamp in the evening. */
constexpr Look everglades = {
    .colors =
        {
            .titleBar = 0x1E4B3C,
            .titleText = 0xF6F5E6,
            .selectionLeft = 0xF7E7A6,
            .selectionRight = 0xF7E7A6,
            .selectionMark = 0xE8792F,
            .selectedText = 0x12281F,
            .selectedValues = 0x7A4A00,
            .selectedControls = 0x2F6B3A,
            .background = 0x0E2019,
            .rowText = 0xF6F5E6,
            .valueText = 0xF7D774,
            .controls = 0xA9D86E,
            .icons = 0xB9D59A,
            .headingText = 0xB9D59A,
            .headingLines = 0x4F7C5A,
            .quietText = 0x98AB93,
            .buttonBar = 0x1E4B3C,
            .buttonText = 0xDCE4D2,
            .explanationBar = 0x0E2019,
            .explanationText = 0xF6F5E6,
            .message = 0xA9D86E,
            .border = 0xA9D86E,
        },
    .headerHeight = 180,
    .backgroundOpacity = 93,
    .radius = 12,
};

/* Hotels with neon edges in a violet night. */
constexpr Look oceanDrive = {
    .colors =
        {
            .titleBar = 0x2C2360,
            .titleText = 0xF5F2FF,
            .selectionLeft = 0xDCCBFF,
            .selectionRight = 0xB6F1E8,
            .selectionMark = 0x7A4DF0,
            .selectedText = 0x17123A,
            .selectedValues = 0x3E1F96,
            .selectedControls = 0x4B2BB0,
            .background = 0x14102E,
            .rowText = 0xF5F2FF,
            .valueText = 0x8CF0E2,
            .controls = 0x8CF0E2,
            .icons = 0xC9B6FF,
            .headingText = 0xC9B6FF,
            .headingLines = 0x6A55B8,
            .quietText = 0x9F98C2,
            .buttonBar = 0x2C2360,
            .buttonText = 0xDBD5F0,
            .explanationBar = 0x14102E,
            .explanationText = 0xF5F2FF,
            .message = 0x8CF0E2,
            .border = 0x8CF0E2,
        },
    .headerHeight = 180,
    .backgroundOpacity = 93,
    .radius = 14,
};

/* A low header, and one calm surface inside a thin border. */
constexpr Look sunset = {
    .colors =
        {
            .titleBar = 0x23122B,
            .titleText = 0xFFF8F2,
            .selectionLeft = 0xFFB59C,
            .selectionRight = 0xFF8F86,
            .selectionMark = 0xFFB59C,
            .selectedText = 0x2A0F1C,
            .selectedValues = 0x7A1830,
            .selectedControls = 0x9E2440,
            .background = 0x23122B,
            .rowText = 0xFFF8F2,
            .valueText = 0xFFE3D6,
            .controls = 0xFF8F86,
            .icons = 0xFF9E8C,
            .headingText = 0xFF8F86,
            .headingLines = 0x8E4A5C,
            .quietText = 0xA894AC,
            .buttonBar = 0x23122B,
            .buttonText = 0xF3E6EC,
            .explanationBar = 0x23122B,
            .explanationText = 0xFFF8F2,
            .message = 0xFF9E8C,
            .border = 0xE8685F,
        },
    .headerHeight = 95,
    .backgroundOpacity = 94,
    .radius = 16,
    .border = 2,
    .titleFont = TextFont::Condensed,
    .rowFont = TextFont::Condensed,
    .controls = ControlShape::Round,
    .selection = SelectionShape::Rounded,
};

constexpr BuiltInTheme themes[] = {
    {.name = "Dusk", .header = "dusk", .look = dusk},
    {.name = "Dusk Compact", .header = "dusk-compact", .look = duskCompact},
    {.name = "Daylight", .header = "daylight", .look = daylight},
    {.name = "Flamingo", .header = "flamingo", .look = flamingo},
    {.name = "Everglades", .header = "everglades", .look = everglades},
    {.name = "Ocean Drive", .header = "ocean-drive", .look = oceanDrive},
    {.name = "Sunset", .header = "sunset", .look = sunset},
};

} // namespace

const List<const BuiltInTheme> builtInThemes = themes;

} // namespace ol
