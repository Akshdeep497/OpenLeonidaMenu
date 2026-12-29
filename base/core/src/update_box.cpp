#include "core/update_box.hpp"

#include "core/host.hpp"
#include "core/shared.hpp"
#include "ol/theme.hpp"
#include "ol/update.hpp"
#include "ol_version.hpp"

namespace ol {

void followNewestVersion() {
    UpdateBox &box = host()->shared->update;
    const int32_t newest = newestVersion();
    if (isNewer(newest, versionNumber(version::menu)) && newest > config.announcedVersion) {
        config.announcedVersion = newest;
    }
    box.announced = config.announcedVersion;
    box.isWanted = config.updateCheck ? 1 : 0;
}

int32_t newestVersion() {
    if (!config.updateCheck) {
        return newest::notAsked;
    }
    return host() && host()->shared ? host()->shared->update.newest : newest::notKnownYet;
}

} // namespace ol
