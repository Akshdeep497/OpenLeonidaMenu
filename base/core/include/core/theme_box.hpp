#pragma once

#include "ol/theme.hpp"
#include "ol/types.hpp"

namespace ol {

/* What a theme of the player says. Everything but the name may be missing: a color is noColor then, and a number is
 * notSet. */
struct OwnTheme {
    static constexpr int32_t nameSize = 64;
    static constexpr int32_t notSet = -1;

    char name[nameSize];               /* of its folder */
    uint32_t colors[coloredPartCount]; /* by ColoredPart */
    int32_t headerHeight;
    int32_t backgroundOpacity;
    int32_t radius;
    int32_t border;
    int32_t innerLines;
    int32_t titleFont; /* the number of a TextFont */
    int32_t rowFont;
    int32_t controls;  /* the number of a ControlShape */
    int32_t selection; /* the number of a SelectionShape */
};

/*
 * The themes that the player put on the console. The loader fills in the list before the core starts, and later the
 * picture of the theme that the core asks for. Each field is written by one side only.
 */
struct ThemeBox {
    static constexpr int32_t most = 16;
    static constexpr uint32_t placeBits = 8;
    static constexpr uint32_t placeMask = (1U << placeBits) - 1;

    /* At the normal size of the menu, the picture has just these pixels. A lower header has fewer lines. */
    static constexpr int32_t headerWidth = 806;
    static constexpr int32_t mostHeaderLines = 218;
    static constexpr int32_t fullHeader = 190; /* the height that has all lines */

    static constexpr int32_t headerLines(int32_t height) {
        return clamp(height * mostHeaderLines / fullHeader, 1, mostHeaderLines);
    }
    static constexpr int32_t pixelSize = 3; /* red, green, blue */

    struct Answer {
        uint32_t hasHeader; /* or else the menu shows that of its first theme */
        int32_t headerLines;
        uint32_t wanted; /* what it was asked for, so that an old answer can be told from a new one */
    };

    int32_t count;
    OwnTheme themes[most];

    /* What the core asks for. `wanted` comes last, and is the place of a theme + 1, and above it a number that changes,
     * from placeBits on. */
    int32_t headerHeight;
    uint32_t background; /* shows where the picture is transparent */
    uint32_t wanted;

    Answer answer;
    uint8_t header[headerWidth * mostHeaderLines * pixelSize];
};

} // namespace ol
