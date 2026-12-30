#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/own_pictures.hpp"
#include "core/preview.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

StationBox &box() {
    return test::game.host.shared->music.stations;
}

void addStation(const char *name, uint32_t songs, uint32_t picture) {
    StationBox::Station &station = box().stations[box().count++];
    TextWriter(station.name).append(name);
    station.songCount = songs;
    station.picture = picture;
}

} // namespace

TEST(findsThePictureOfAStationByItsUrl) {
    test::start();
    addStation("", 2, 0);
    addStation("Jazz", 1, 0x80000001);
    CHECK_EQUAL(Music::stationPicture(0), 0U);
    const uint64_t name = Music::stationPicture(1);
    CHECK(isOwnPicture(name));
    CHECK(!isOwnPicture(0));
    CHECK(!isOwnPicture(0x80000001));

    const std::string url = ownPictureUrl(name).text();
    CHECK_EQUAL(url, "img://" + std::to_string(name) + "/-2147483647");
    const Picture picture = ownPictureAt(url.c_str());
    CHECK(picture.data == box().pictures[1]);
    CHECK_EQUAL(picture.width, int32_t{StationBox::pictureSide});
    CHECK(ownPictureAt(("img://" + std::to_string(name) + "/5").c_str()).data != nullptr);
    CHECK(ownPictureAt(("img://" + std::to_string(name)).c_str()).data == nullptr);
    CHECK(ownPictureAt("img://0/5").data == nullptr);
    CHECK(ownPictureAt("").data == nullptr);
    box().stations[1].picture = 3;
    CHECK(ownPictureAt(url.c_str()).data == nullptr);
}

TEST(showsAnOwnPictureOnTheCard) {
    test::start();
    addStation("Jazz", 1, 5);
    test::noCarPicture = {.name = Music::stationPicture(0)};
    test::openMenu();
    CHECK(test::choose("Pictures"));
    CHECK_EQUAL(ownPreview(), 0U);
    test::select("No car");
    CHECK(isPreviewVisible());
    CHECK_EQUAL(ownPreview(), Music::stationPicture(0));
    CHECK_EQUAL(fakeGfx.url, ownPictureUrl(ownPreview()).text());
    CHECK(fake::drawTextureCalls.empty());
    const int32_t loads = fakeGfx.loads;
    test::frames(5);
    CHECK_EQUAL(fakeGfx.loads, loads);

    box().stations[0].picture = 6; /* another file */
    test::noCarPicture = {.name = Music::stationPicture(0)};
    test::frame();
    CHECK_EQUAL(fakeGfx.url, ownPictureUrl(ownPreview()).text());
    CHECK_EQUAL(fakeGfx.loads, loads + 1);
    test::noCarPicture = {};
    test::frame();
    CHECK(!isPreviewVisible());
}

TEST(tellsAboutTheStationsOfThePlayer) {
    test::start();
    CHECK_EQUAL(Music::stationCount(), 0);
    CHECK_EQUAL(Music::stationName(0), "");
    addStation("", 2, 0);
    addStation("Jazz", 1, 0);
    CHECK_EQUAL(Music::stationCount(), 2);
    CHECK_EQUAL(Music::stationName(1), "Jazz");
    CHECK_EQUAL(Music::songCountOf(0), 2);
    CHECK_EQUAL(Music::songCountOf(2), 0);

    const MusicBox::Wanted &wanted = test::game.host.shared->music.wanted;
    Music::chooseStation(0);
    Music::chooseStation(2);
    CHECK(!Music::isReadingFolder());
    Music::chooseStation(1);
    CHECK_EQUAL(Music::station(), 1);
    CHECK(Music::isReadingFolder());
    CHECK_EQUAL(wanted.stations, 0U);
    Music::readFolder();
    CHECK_EQUAL(wanted.stations, 1U);
    CHECK_EQUAL(wanted.list, 2U);
}
