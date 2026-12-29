#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ol_loader/block_decoder.hpp"

namespace ol::loader {

struct Image {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<Color> pixels; /* row by row */
};

/* From a picture as the core sends it: see PictureData. Nothing when it is not complete. */
std::optional<Image> readPicture(std::span<const uint8_t> bytes);

/* As a PNG file, which every browser can show. It is not made smaller, as it only goes over the local network. */
std::string writePng(const Image &image);

/* The one that ends each chunk of a PNG file, over its name and data. */
uint32_t checksum(std::string_view bytes);

} // namespace ol::loader
