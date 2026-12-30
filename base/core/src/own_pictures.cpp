#include "core/own_pictures.hpp"

#include "ol/text.hpp"

namespace ol {

namespace {

constexpr uint64_t numberMask = 0xffffffff;
constexpr uint64_t firstName = 0x4f4c'5354'0000'0000; /* "OLST" */

/* What comes before the texture. */
class DictionaryUrl {
  public:
    explicit DictionaryUrl(uint64_t name) { TextWriter(text_).append("img://", static_cast<int64_t>(name), "/"); }

    [[nodiscard]] const char *text() const { return text_; }

    [[nodiscard]] bool isStartOf(const char *url) const {
        const char *start = text_;
        while (*start != '\0' && *start == *url) {
            start++;
            url++;
        }
        return *start == '\0';
    }

  private:
    char text_[40];
};

} // namespace

uint64_t ownPictureName(uint32_t number) {
    return number != 0 ? firstName | number : 0;
}

bool isOwnPicture(uint64_t name) {
    return (name & ~numberMask) == firstName;
}

NumberedUrl ownPictureUrl(uint64_t name) {
    return {DictionaryUrl(name).text(), static_cast<int32_t>(name & numberMask)};
}

Picture ownPictureAt(const char *url) {
    const StationBox &box = host()->shared->music.stations;
    for (int32_t i = 0; i < StationBox::most; i++) {
        const uint32_t number = __atomic_load_n(&box.stations[i].picture, __ATOMIC_ACQUIRE);
        if (number != 0 && DictionaryUrl(ownPictureName(number)).isStartOf(url)) {
            return {
                .data = box.pictures[i],
                .width = StationBox::pictureSide,
                .height = StationBox::pictureSide,
                .format = Picture::Format::Rgb,
            };
        }
    }
    return {};
}

} // namespace ol
