#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/notice.hpp"

using namespace ol;

namespace {

void startLoading() {
    test::game.loading = 2;
    test::game.focus = 2;
    test::frame();
}

} // namespace

TEST(waitsThroughTheFlyover) {
    test::start();
    test::onFrame = [] {
        const TextSpan spans[] = {{.text = "playing", .size = 20, .color = 0xFFFFFF}};
        showOverlayText({.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 20.0F}, spans);
    };
    startLoading();
    test::game.loading = 0;
    test::frames(200);
    CHECK(!isInPlay());
    CHECK_EQUAL(fakeGfx.text, "");
    CHECK_EQUAL(test::frame(test::openCombo), 0);

    test::game.focus = 0;
    test::frames(4);
    test::game.warp = 2;
    test::frames(60);
    CHECK(!isInPlay());

    test::game.warp = 0;
    test::frames(40);
    CHECK(isInPlay());
    CHECK(test::shows("playing"));
    test::onFrame = nullptr;
}

TEST(scriptsDoNotInterruptPlay) {
    test::start();
    test::game.focus = 1;
    test::game.warp = 1;
    test::frames(5);
    CHECK(isInPlay());
}

TEST(loadingASaveClosesTheMenu) {
    test::start();
    test::press(test::openCombo);
    CHECK(test::shows("Main Page"));
    startLoading();
    CHECK(!isInPlay());
    CHECK_EQUAL(test::frame(buttons::cross), 0);

    test::game.loading = 0;
    test::game.focus = 0;
    test::frames(40);
    CHECK(isInPlay());
    test::game.player = nullptr;
    test::frame();
    CHECK(!isInPlay());
}

TEST(greetsOnceWithTheChosenCombo) {
    test::start("open_left=6\nopen_right=1");
    showNotice("Something else.");
    test::frames(3);
    CHECK_EQUAL(test::game.message, "Something else.");
    test::game.clock += 5'000'000;
    test::frames(2);
    CHECK(test::game.message.find("Press R1 + L3 to open it") != std::string::npos);

    test::game.clock += 10'000'000;
    test::frame();
    test::game.message.clear();
    startLoading();
    test::game.loading = 0;
    test::game.focus = 0;
    test::frames(60);
    CHECK_EQUAL(test::game.message, "");
}

TEST(theGreetingGoesWhenTheMenuOpens) {
    test::start();
    test::frames(3);
    CHECK(test::shows(" loaded. Press "));
    test::openMenu();
    CHECK(!test::shows(" loaded. Press "));
}

TEST(aTextWithCodesIsNotAddedWhileItIsOnTheScreen) {
    test::start();
    CHECK(showHelp("~b~No room."));
    CHECK(showHelp("~b~No room."));
    CHECK_EQUAL(test::game.helpCalls, 1);
    CHECK(showHelp("~b~Saved."));
    CHECK_EQUAL(test::game.helpCalls, 2);
    test::game.clock += 11'000'000;
    CHECK(showHelp("~b~Saved."));
    CHECK_EQUAL(test::game.helpCalls, 3);
}
