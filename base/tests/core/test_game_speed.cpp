#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

/* A game that tells how fast it should run. */
class SpeedGame {
  public:
    SpeedGame() {
        test::start();
        speed = 1.0F;
        test::put(addresses::scriptTimeScale, &speed);
        test::frame();
    }

    SpeedGame(const SpeedGame &) = delete;
    SpeedGame &operator=(const SpeedGame &) = delete;

    ~SpeedGame() { test::onFrame = nullptr; }

    static inline float speed; /* what the game reads */
};

} // namespace

TEST(slowMotionLastsAsLongAsItIsAskedFor) {
    const SpeedGame game;
    test::onFrame = [] {
        World::slowDown(0.5F);
        World::slowDown(0.25F);
        World::slowDown(0.75F);
    };
    test::frames(3);
    CHECK_EQUAL(SpeedGame::speed, 0.25F);
    test::onFrame = [] { World::slowDown(0.0F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, World::slowest);
    test::onFrame = nullptr;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

TEST(theGameKeepsItsOwnSlowMotion) {
    const SpeedGame game;
    SpeedGame::speed = 0.3F;
    test::frames(3);
    CHECK_EQUAL(SpeedGame::speed, 0.3F);
    test::onFrame = [] { World::slowDown(0.5F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.3F); /* slower than what is asked for */
    SpeedGame::speed = 1.0F;             /* it ends while the menu has its own */
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.5F);
    test::onFrame = nullptr;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

TEST(anotherBuildGetsTheGameAtItsOwnSpeed) {
    const SpeedGame game;
    test::onFrame = [] { World::slowDown(0.5F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.5F);
    test::game.host.shared->leave.isAsked = 1;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}
