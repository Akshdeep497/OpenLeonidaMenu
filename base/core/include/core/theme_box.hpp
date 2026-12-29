#pragma once

#include "ol/theme.hpp"
#include "ol/types.hpp"

namespace ol {

/* What a theme of the player says. Everything but the name may be missing: a color is noColor then, and a number is
 * notSet. */
struct OwnTheme {
    static constexpr int32_t nameSize = 64;
    static constexpr int32_t notSet = -1;

    char name[nameSize]; /* of its folder */
    uint32_t left;       /* as in Accent */
    uint32_t right;
    uint32_t text;
    uint32_t colors[coloredPartCount]; /* by ColoredPart */
    int32_t barOpacity;
    int32_t backgroundOpacity;
    int32_t radius;
    int32_t titleFont;
    int32_t rowFont;
};

/*
 * The themes that the player put on the console. The loader fills in the list before the core starts, and later the
 * pictures of the theme that the core asks for. Each field is written by one side only.
 */
struct ThemeBox {
    static constexpr int32_t most = 16;
    static constexpr uint32_t placeBits = 8;
    static constexpr uint32_t placeMask = (1U << placeBits) - 1;

    /* The panel at its normal size has just these pixels. */
    static constexpr int32_t pictureWidth = 806;
    static constexpr int32_t headerHeight = 218;
    static constexpr int32_t footerHeight = 76;
    static constexpr int32_t pixelSize = 3; /* red, green, blue */

    struct Answer {
        uint32_t hasHeader; /* or else the menu keeps its own */
        uint32_t hasFooter;
        uint32_t wanted; /* what it was asked for, so that an old answer can be told from a new one */
    };

    int32_t count;
    OwnTheme themes[most];
    uint32_t wanted; /* the place of a theme + 1, and above it a number that changes, from placeBits on */
    Answer answer;
    uint8_t header[pictureWidth * headerHeight * pixelSize];
    uint8_t footer[pictureWidth * footerHeight * pixelSize];
};

} // namespace ol
