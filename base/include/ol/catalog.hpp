#pragma once

#include "ol/menu.hpp"

/* Pages for a long list in groups, such as the vehicles: one page with the groups, and one for each
 * group with its entries and their pictures. */

namespace ol {

struct CatalogEntry {
    const char *name = "";
    uint64_t id = 0;
    Texture picture;
    const char *rowId = nullptr; /* for a name that is in the player's language: see Item::id */

    /* More words that a search finds it by, such as who makes a car: see Item::foundBy and Catalog::usesFoundBy. */
    const char *foundBy = nullptr;
};

struct CatalogGroup {
    const char *name = "";
    uint32_t icon = 0;
    List<const CatalogEntry> entries;
};

struct Catalog {
    static constexpr int32_t mostGroups = 51;
    static constexpr int32_t mostEntries = 400; /* in one group */
    static constexpr int32_t mostExtra = 4;     /* more items above the groups */

    List<const CatalogGroup> groups;
    void (*choose)(const CatalogEntry &entry) = nullptr;
    const OffsetId *needs = nullptr;
    const Item *above = nullptr; /* one more item, above the groups */
    List<const Item> extra;      /* more items above the groups, after `above` */

    /* Whether a search finds the entries by their `foundBy` too. For one of several catalogs with the same entries, so
     * that such a search lists each of them once. */
    bool usesFoundBy = false;

    /* The game's own name for an entry in the player's language, or nullptr to show the name in the list. A note at
     * the end of that name, such as "(old)", stays behind the game's name. */
    const char *(*gameNameOf)(const CatalogEntry &entry) = nullptr;

    /* Fills the page with the groups. Call it from the page's `opened`. */
    void open(Page &page) const;

    /* Fills the page with the entries of one group. */
    void openGroup(Page &page, int32_t group) const;
};

} // namespace ol
