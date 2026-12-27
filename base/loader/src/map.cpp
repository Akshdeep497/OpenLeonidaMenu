#include "ol_loader/inject.hpp"

#include <algorithm>
#include <cstring>
#include <memory>

#include "core/host.hpp"
#include "core_image.hpp"
#include "ol_loader/code_hooks.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/relocations.hpp"
#include "ol_loader/verify.hpp"
#include "ol_version.hpp"
#include "ui_images.hpp"

namespace ol::loader {

namespace {

/* Gives out parts of the region one after the other. */
class RegionPlan {
  public:
    explicit constexpr RegionPlan(size_t used) : size_(used) {}

    constexpr size_t reserve(size_t size) {
        constexpr size_t alignment = 16;
        const size_t start = (size_ + alignment - 1) / alignment * alignment;
        size_ = start + size;
        return start;
    }

    [[nodiscard]] constexpr size_t pages() const {
        return (size_ + Process::pageSize - 1) / Process::pageSize * Process::pageSize;
    }

  private:
    size_t size_;
};

/* Where each part goes in the region, after the core itself. */
struct Layout {
    size_t host;
    size_t version;
    size_t title;
    size_t trampolines;
    size_t codeHooks;
    size_t settings;
    size_t shared;
    size_t header;
    size_t footer;
    size_t size;

    static Layout of(const Game &game, size_t settingsSize) {
        RegionPlan plan(image::memorySize);
        Layout at = {};
        at.host = plan.reserve(sizeof(Host));
        at.version = plan.reserve(std::strlen(game.build->version) + 1);
        at.title = plan.reserve(game.title.size() + 1);
        at.trampolines = plan.reserve(LoadedCore::trampolinesSize);
        at.codeHooks = plan.reserve(CodeHooks::roomSize);
        at.settings = plan.reserve(settingsSize);
        at.shared = plan.reserve(sizeof(SharedBlock));
        at.header = plan.reserve(sizeof artwork::headerData);
        at.footer = plan.reserve(sizeof artwork::footerData);
        at.size = plan.pages();
        return at;
    }
};

/* Puts bytes at a place in the region. */
void put(const SharedMemory &memory, size_t place, Bytes bytes) {
    std::ranges::copy(bytes, memory.bytes().subspan(place).begin());
}

/* The core is linked at 0, and gets the addresses for the region here. */
void putCore(const SharedMemory &memory, uint64_t region) {
    const std::span<uint8_t> core = memory.bytes().first(std::size(image::bytes));
    std::ranges::copy(image::bytes, core.begin());
    std::vector<uint64_t> places((image::relocationsEnd - image::relocationsStart) / sizeof(uint64_t));
    std::memcpy(places.data(), image::bytes + image::relocationsStart, places.size() * sizeof(uint64_t));
    moveAddresses(core, places, region);
}

/* With the zero at its end. */
Bytes bytesOfText(const char *text) {
    return {reinterpret_cast<const uint8_t *>(text), std::strlen(text) + 1};
}

/* Puts the host table there, and what it points to. */
void putHost(const Game &game, const std::string &settings, const SharedMemory &memory, uint64_t region,
             const Layout &at) {
    const Process &process = game.process;
    const uint64_t clock = process.systemFunction("sceKernelGetProcessTime");
    if (clock == 0) {
        log("map: sceKernelGetProcessTime not found, the menu has no clock");
    }

    const auto host = std::make_unique<Host>();
    for (uint32_t i = 0; i < offsetCount; i++) {
        host->offsets[i] = game.build->entry(i, game.base);
    }
    /* These are addresses in the game, not here. */
    host->imageBase = game.base;
    host->clock = reinterpret_cast<uint64_t (*)()>(clock);
    host->header = artwork::header;
    host->header.data = reinterpret_cast<const uint8_t *>(region + at.header);
    host->footer = artwork::footer;
    host->footer.data = reinterpret_cast<const uint8_t *>(region + at.footer);
    host->gameVersion = reinterpret_cast<const char *>(region + at.version);
    host->gameTitle = reinterpret_cast<const char *>(region + at.title);
    host->shared = reinterpret_cast<SharedBlock *>(region + at.shared);
    if (!settings.empty()) {
        host->settings = reinterpret_cast<const char *>(region + at.settings);
        host->settingsLength = settings.size();
    }
    const auto shared = std::make_unique<SharedBlock>();
    shared->magic = SharedBlock::expectedMagic;

    log("map: core at ", Hex{region}, ", settings ", settings.size(), " bytes");
    put(memory, at.version, bytesOfText(game.build->version));
    put(memory, at.title, bytesOfText(game.title.c_str()));
    put(memory, at.shared, bytesOf(*shared));
    put(memory, at.settings, {reinterpret_cast<const uint8_t *>(settings.data()), settings.size()});
    put(memory, at.header, artwork::headerData);
    put(memory, at.footer, artwork::footerData);
    put(memory, at.host, bytesOf(*host));
}

} // namespace

std::optional<LoadedCore> loadCore(const Game &game) {
    const Process &process = game.process;
    std::string settings = readFile(files::settings).value_or("");
    settings.resize(std::min(settings.size(), size_t{SharedBlock::settingsCapacity}));
    const Layout at = Layout::of(game, settings.size());
    const std::vector<MemoryRange> used = process.memory();
    if (!isInside(used, game.base)) {
        log("map: cannot tell what memory pid ", process.id(), " uses, trying ", Hex{usualRegion});
    }
    const std::optional<uint64_t> place = chooseRegion(game.base, at.size, used);
    if (!place) {
        log("map: no free place near the game at ", Hex{game.base});
        return std::nullopt;
    }
    const std::optional<SharedMemory> memory = SharedMemory::create(at.size);
    if (!memory || !mapInGame(game, *memory, *place)) {
        log("map: could not share ", Hex{at.size}, " bytes with pid ", process.id());
        return std::nullopt;
    }
    const uint64_t region = *place;
    if (!process.makeExecutable(region, at.size)) {
        log("map: could not make ", Hex{region}, " executable");
        return std::nullopt;
    }
    putCore(*memory, region);
    putHost(game, settings, *memory, region, at);
    /* The core starts by itself on the first hooked call once it sees the host table. */
    put(*memory, image::bootHost, bytesOf(uint64_t{region + at.host}));
    log("map: ", Hex{at.size}, " bytes at ", Hex{region});
    return LoadedCore{
        .trampolines = region + at.trampolines,
        .codeHooks = region + at.codeHooks,
        .shared = region + at.shared,
        .tick = region + image::tick,
        .pad = region + image::pad,
        .render = region + image::render,
        .image = region + image::image,
        .sound = region + image::sound,
    };
}

} // namespace ol::loader
