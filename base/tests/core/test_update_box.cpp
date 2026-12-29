#include "check.hpp"
#include "game.hpp"

#include "core/host.hpp"
#include "core/shared.hpp"
#include "ol/theme.hpp"
#include "ol/update.hpp"

using namespace ol;

namespace {

constexpr int32_t higher = 999'000'001;

const UpdateBox &box() {
    return host()->shared->update;
}

} // namespace

TEST(looksForANewVersionOnlyWhenThePlayerWantsIt) {
    test::start();
    test::game.newestVersion = higher;
    test::frame();
    CHECK(!config.updateCheck);
    CHECK_EQUAL(uint32_t{box().isWanted}, 0U);
    CHECK_EQUAL(newestVersion(), newest::notAsked);
    CHECK_EQUAL(config.announcedVersion, 0);
    config.updateCheck = true;
    test::frame();
    CHECK_EQUAL(uint32_t{box().isWanted}, 1U);
    CHECK_EQUAL(newestVersion(), higher);
}

TEST(remembersWhichVersionThePlayerWasToldOf) {
    test::start("update_check=1\nannounced_version=998000000\n");
    test::frame();
    CHECK_EQUAL(int32_t{box().announced}, 998'000'000);
    test::game.newestVersion = higher;
    test::frame();
    CHECK_EQUAL(config.announcedVersion, higher);
    test::game.newestVersion = newest::notReached;
    test::frame();
    CHECK_EQUAL(int32_t{box().announced}, higher);
}

TEST(aVersionThatIsNotNewerIsNotRemembered) {
    test::start("update_check=1\n");
    test::game.newestVersion = 1;
    test::frame();
    CHECK_EQUAL(config.announcedVersion, 0);
}
