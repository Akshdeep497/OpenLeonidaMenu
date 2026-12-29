#pragma once

#include "ol/types.hpp"

namespace ol {

/* How the core has the loader look for a newer version of the menu. Each field is written by one side only. */
struct UpdateBox {
    volatile int32_t announced; /* the newest version that the player was told of, written before the next one */
    volatile uint32_t isWanted; /* by the player */
    volatile int32_t newest;    /* as newestVersion() */
};

/* Tells the loader what the player wants, and remembers which version it told them of. Call it once per frame. */
void followNewestVersion();

} // namespace ol
