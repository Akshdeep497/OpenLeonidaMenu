#pragma once

#include "ol/types.hpp"

/* The colors that the game itself has for what it sells, as 0xRRGGBB. All of these return noColor where it has none, or
 * no single one, such as for a pattern. */

namespace ol {

enum class Surface : uint8_t {
    Opaque,
    Glass, /* shown as if it lay on white */
};

/* What a shop of the game shows for an item. */
uint32_t swatchOf(uint32_t item, Surface surface = Surface::Opaque);

/* The glass of a light, from the ids of what its part changes. */
uint32_t lightTintOf(uintptr_t changeCount, uintptr_t changes);

} // namespace ol
