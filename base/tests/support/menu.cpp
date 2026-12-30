#include "menu.hpp"

namespace ol {

namespace {

/* All colors are the same, but for the ones that a test looks at. */
constexpr Look lookWith(uint32_t main, uint32_t other) {
    return {
        .colors =
            {
                .titleBar = main,
                .titleText = 0xFFFFFF,
                .selectionLeft = main,
                .selectionRight = other,
                .selectionMark = other,
                .selectedText = 0xFFFFFF,
                .selectedValues = 0xFFFFFF,
                .selectedControls = 0xFFFFFF,
                .background = 0x0A0A0A,
                .rowText = 0xFFFFFF,
                .valueText = 0xFFFFFF,
                .controls = main,
                .icons = 0xFFFFFF,
                .headingText = 0xFFFFFF,
                .headingLines = main,
                .quietText = 0x8C8C8C,
                .buttonBar = other,
                .buttonText = 0xFFFFFF,
                .explanationBar = 0x0A0A0A,
                .explanationText = 0xFFFFFF,
                .message = main,
                .border = main,
            },
        .radius = 15,
        .titleFont = TextFont::Condensed,
        .rowFont = TextFont::Condensed,
        .controls = ControlShape::Round,
    };
}

constexpr BuiltInTheme themes[] = {
    {.name = "Red", .header = "first", .look = lookWith(0xFF0000, 0x800000)},
    {.name = "Green", .header = "second", .look = lookWith(0x00FF00, 0x008000)},
    {.name = "Blue", .header = "first", .look = lookWith(0x0000FF, 0x000080)},
};

} // namespace

const List<const BuiltInTheme> builtInThemes = themes;

namespace test {

bool flag;
int32_t speed;
int32_t color;
float size;
uint32_t numbers[4];
char name[8];
int32_t inits;
int32_t prepares;
int32_t frameCalls;
int32_t backgroundCalls;
Events events;
void (*onFrame)();
void (*onRender)();
void (*onHudGone)();
void (*onPictures)();
bool (*onStop)();
void (*onLeaveHud)();
bool plainSwitch;
uint64_t car;
int32_t slot;
const char *slotNames[2] = {"", ""};
const char *const colorNames[] = {"Red", "Green", "Blue", nullptr};
int32_t usedSlot;

namespace {

constexpr IntRange speedRange = {.min = 0, .max = 10, .step = 1, .initial = 3};
constexpr FloatRange sizeRange = {.min = 0.5F, .max = 2.0F, .step = 0.25F, .initial = 1.0F, .decimals = 2};

constexpr Setting settings[] = {
    {"flag", flag, true},      {"speed", speed, speedRange},
    {"size", size, sizeRange}, {"color", color, colorNames, 1},
    {"numbers", numbers},      {"name", name},
};

LastUsed lastBoats;
constexpr Setting boatSettings[] = {{"last_boats", lastBoats.numbers()}};
const Feature boatFeature = {.settings = boatSettings};

const Feature feature = {
    .settings = settings,
    .init = [] { inits++; },
    .background = [] { backgroundCalls++; },
    .frame =
        [] {
            frameCalls++;
            if (onFrame) {
                onFrame();
            }
        },
    .events = &events,
    .render =
        [] {
            if (onRender) {
                onRender();
            }
        },
    .hudGone =
        [] {
            if (onHudGone) {
                onHudGone();
            }
        },
    .stop = [] { return !onStop || onStop(); },
    .leaveHud =
        [] {
            if (onLeaveHud) {
                onLeaveHud();
            }
        },
};

constexpr Setting plainSettings[] = {{"plain", plainSwitch, false}};
const Feature plainFeature = {.settings = plainSettings};
const Feature emptyFeature = {};

constexpr Item innerItems[] = {
    Toggle("Flag", flag),
    Number("Speed", speed, speedRange, "x"),
};
constexpr Page innerPage = {.title = "Inner Page", .items = innerItems};

/* The second one is square. */
constexpr Texture pictures[] = {{.name = 0xA1}, {.name = 0xB1, .square = true}, {}, {.name = 0xC1, .ownShape = true}};

constexpr Item pictureItems[] = {
    Section("Cars"),
    Info("Car A", nullptr).with(&pictures[0]).color(0x1a2b3c),
    Info("Car B", nullptr).with(&pictures[1]),
    Info("No car", nullptr).with(&pictures[2]),
    Info("Car C", nullptr).with(&pictures[3]),
};
constexpr Page picturePage = {
    .title = "Cars",
    .items = pictureItems,
    .opened =
        [](const Page & /*page*/) {
            if (onPictures) {
                onPictures();
            }
        },
    .picture = [](const Item &item) { return item.context<Texture>(); },
    .hasFixedRows = true,
};

constexpr CatalogEntry fastCars[] = {{.name = "Rocket", .id = 11}, {.name = "Comet", .id = 12}};
constexpr CatalogEntry slowCars[] = {{.name = "Tractor", .id = 21}, {.name = "Truck", .id = 22}};
constexpr CatalogGroup carGroups[] = {{.name = "Fast", .entries = fastCars}, {.name = "Slow", .entries = slowCars}};
constexpr Catalog garage = {.groups = carGroups, .choose = [](const CatalogEntry &entry) { car = entry.id; }};
Page garagePage = {
    .title = "Garage",
    .opened = [](const Page & /*page*/) { garage.open(garagePage); },
    .keepsRows = true,
};

constexpr CatalogEntry spareParts[] = {{.name = "Anchor", .id = 41}};
constexpr CatalogGroup partGroups[] = {{.name = "Spare", .entries = spareParts}};
constexpr Catalog parts = {.groups = partGroups, .choose = [](const CatalogEntry &entry) { car = entry.id; }};
Page partsPage = {
    .title = "Boat parts",
    .opened = [](const Page & /*page*/) { parts.open(partsPage); },
    .keepsRows = true,
};
constexpr Item partsItem = Submenu("Boat parts", partsPage);

constexpr CatalogEntry smallBoats[] = {{.name = "Canoe", .id = 31, .picture = {.name = 0xD1}},
                                       {.name = "Raft", .id = 32}};
constexpr CatalogEntry bigBoats[] = {{.name = "Ferry", .id = 33}};
constexpr CatalogGroup boatGroups[] = {{.name = "Small", .entries = smallBoats}, {.name = "Big", .entries = bigBoats}};
constexpr Catalog harbor = {
    .groups = boatGroups,
    .choose =
        [](const CatalogEntry &entry) {
            car = 1000 + entry.id;
            lastBoats.add(entry);
        },
    .above = &partsItem,
    .lastUsed = &lastBoats,
};
Page harborPage = {
    .title = "Harbor",
    .opened = [](const Page & /*page*/) { harbor.open(harborPage); },
    .keepsRows = true,
};

constexpr Page nearbyPage = {.title = "Nearby", .items = innerItems, .opened = [](const Page & /*page*/) {}};

constexpr IntRange slotRange = {.min = 1, .max = 2, .step = 1, .initial = 1};
char slotLabels[2][16];
void useSlot(const Item &item) {
    usedSlot = item.context<int32_t>();
}
constexpr int32_t slotNumbers[] = {1, 2};
constexpr Item allSlotItems[] = {
    Action(slotLabels[0], useSlot).with(&slotNumbers[0]).id("slot_1"),
    Action(slotLabels[1], useSlot).with(&slotNumbers[1]).id("slot_2"),
};
constexpr Page allSlotsPage = {
    .title = "All slots",
    .items = allSlotItems,
    .opened =
        [](const Page & /*page*/) {
            for (int32_t i = 0; i < count(slotLabels); i++) {
                TextWriter(slotLabels[i]).append(slotNames[i]);
            }
        },
    .hasFixedRows = true,
};
constexpr Item slotItems[] = {
    Number("Slot", slot, slotRange),
    Action("Use the slot", [] { usedSlot = slot; }).addedAs([](TextWriter &out) {
        out.append("all_slots/slot_", slot);
    }),
    Submenu("All slots", allSlotsPage),
};
constexpr Page slotsPage = {.title = "Slots", .items = slotItems};

constexpr Item mainItems[] = {
    Submenu("Inner", innerPage),
    Number("Scale", config.theme.scale, layout::scale, "%"),
    Submenu("Pictures", picturePage),
    Submenu("Wheel", quickWheelPage),
    Submenu("Quick access", quickAccessPage),
    Submenu("Hotkeys", hotkeysPage),
    Submenu("Garage", garagePage),
    Submenu("Harbor", harborPage),
    Submenu("Nearby", nearbyPage),
    Submenu("Slots", slotsPage),
};
constexpr Page mainPage = {.title = "Main Page", .items = mainItems};

const Feature *features[] = {
    &emptyFeature, &feature, &emptyFeature, &emptyFeature, &emptyFeature, &emptyFeature, &boatFeature,
};

} // namespace

void usePlainSwitch(bool on) {
    features[0] = on ? &plainFeature : &emptyFeature;
}

void useQuickWheel(bool on) {
    features[2] = on ? &quickWheelFeature : &emptyFeature;
}

void useShortcuts(bool on) {
    useQuickWheel(on);
    features[3] = on ? &quickAccessFeature : &emptyFeature;
    features[4] = on ? &hotkeysFeature : &emptyFeature;
    features[5] = on ? &pinsFeature : &emptyFeature;
}

} // namespace test

const MenuDefinition menuDefinition = {
    .firstPage = test::mainPage,
    .features = test::features,
    .prepare = [] { test::prepares++; },
};

} // namespace ol
