#include "ol_loader/loader_lock.hpp"

#include <algorithm>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto pause = 20ms;

} // namespace

LoaderLock::LoaderLock(const char *path) : file_(open(path, O_CREAT | O_RDWR, 0666)) {}

LoaderLock::~LoaderLock() {
    release();
}

/* A loader that crashes does not get here, so the file still says that it was running. */
void LoaderLock::release() {
    if (isHeld_) {
        tell(State::Left);
        isHeld_ = false;
    }
    if (file_ >= 0) {
        close(file_);
        file_ = -1;
    }
}

void LoaderLock::makeRoom() {
    own_.place = {};
    release();
}

/* A console where the file cannot be made has no lock, and works without. */
bool LoaderLock::take() {
    if (file_ >= 0 && flock(file_, LOCK_EX | LOCK_NB) != 0) {
        return false;
    }
    isHeld_ = true;
    own_.place = read().place;
    ask(0);
    tell(State::Starting);
    return true;
}

LoaderLock::Record LoaderLock::read() const {
    Record record;
    const bool isWhole = pread(file_, &record, sizeof record, 0) == static_cast<ssize_t>(sizeof record);
    return isWhole && record.magic == Record::expectedMagic ? record : Record();
}

/* Another loader that has only just started may not have written it yet. */
LoaderLock::Record LoaderLock::readOther() const {
    constexpr int mostTries = 10;
    Record record = read();
    for (int i = 0; i < mostTries && (record.state == State::Unknown || record.state == State::Left); i++) {
        std::this_thread::sleep_for(pause);
        record = read();
    }
    return record;
}

void LoaderLock::write() const {
    static_cast<void>(pwrite(file_, &own_, sizeof own_, 0));
}

uint32_t LoaderLock::asked() const {
    uint32_t number = 0;
    return pread(file_, &number, sizeof number, askedAt) == static_cast<ssize_t>(sizeof number) ? number : 0;
}

void LoaderLock::ask(uint32_t number) const {
    static_cast<void>(pwrite(file_, &number, sizeof number, askedAt));
}

LoaderLock::Turn LoaderLock::waitForTurn(std::chrono::milliseconds patience) {
    constexpr auto longLeave = 10s;
    if (take()) {
        return Turn::Free;
    }
    const Record other = readOther();
    if (other.state == State::Unknown || other.state == State::Left) {
        return Turn::TooOld;
    }
    if (other.state == State::Starting) {
        return Turn::Starting;
    }
    log("lock: a menu is in the game already, asking it to make room");
    const uint32_t number = std::max(other.refused + 1, 1U);
    ask(number);
    const Clock::time_point start = Clock::now();
    bool isTold = false;
    while (!take()) {
        const Record now = read();
        const auto waited = Clock::now() - start;
        if (now.refused == number) {
            return now.refusal == Refusal::CodeChanged ? Turn::CodeChanged : Turn::NotNow;
        }
        if (now.state != State::Leaving && waited >= patience) {
            ask(0);
            return Turn::NotNow;
        }
        if (now.state == State::Leaving && waited >= longLeave && !isTold) {
            isTold = true;
            notify("The menu before this one is still leaving. Go back to the game.");
        }
        std::this_thread::sleep_for(pause);
    }
    return Turn::MadeRoom;
}

void LoaderLock::tell(State state) {
    own_.state = state;
    write();
}

void LoaderLock::tellRunning(const Place &place) {
    own_.place = place;
    tell(State::Running);
}

void LoaderLock::tellLeaving() {
    tell(State::Leaving);
}

bool LoaderLock::isAsked() const {
    const uint32_t number = asked();
    return number != 0 && number != own_.refused;
}

void LoaderLock::refuse(Refusal reason) {
    own_.refused = asked();
    own_.refusal = reason;
    tell(State::Running);
}

} // namespace ol::loader
