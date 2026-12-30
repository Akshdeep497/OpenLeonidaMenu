#include "core/notice.hpp"

#include "core/api.hpp"
#include "core/api_pages.hpp"
#include "ol/game.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

char notice[200];
uint64_t shownAt;  /* microseconds */
uint64_t duration; /* the same */

void endIfOlderThan(uint64_t age) {
    if (clockMicroseconds() - shownAt > age) {
        endNotice();
    }
}

} // namespace

void showNotice(const char *text, float seconds) {
    if (isOpeningUnseen()) {
        return;
    }
    const char *const last = currentNotice();
    const bool isNew = !last || !sameText(last, text);
    TextWriter(notice).append(text);
    shownAt = clockMicroseconds();
    duration = static_cast<uint64_t>(seconds * 1e6F);
    noteMessage(text, isNew);
}

const char *currentNotice() {
    if (notice[0] != '\0' && clockMicroseconds() - shownAt > duration) {
        endNotice();
    }
    return notice[0] != '\0' ? notice : nullptr;
}

void endReadNotice() {
    constexpr uint64_t readAfter = 1'500'000; /* microseconds */
    endIfOlderThan(readAfter);
}

void endNoticeOfMenu() {
    constexpr uint64_t justNow = 100'000; /* microseconds */
    endIfOlderThan(justNow);
}

void endNotice() {
    notice[0] = '\0';
}

} // namespace ol
