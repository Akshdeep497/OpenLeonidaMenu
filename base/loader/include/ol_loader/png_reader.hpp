#pragma once

#include <cstdint>
#include <span>

#include "ol_loader/picture.hpp"

namespace ol::loader {

struct PngFile {
    Image image;
    const char *problem = nullptr; /* why there is no image, to put behind "is not used: " */
};

/* Reads a PNG with 8 bits per color, or with a palette of 8 bits, that is not interlaced and not larger than this. */
inline constexpr uint32_t mostPngSide = 4096;
inline constexpr uint32_t mostPngPixels = 1U << 22U;
PngFile readPng(std::span<const uint8_t> bytes);

} // namespace ol::loader
