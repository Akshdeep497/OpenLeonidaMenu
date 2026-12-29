#include "check.hpp"

#include "ol_loader/loader_lock.hpp"

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace ol::loader;
using namespace std::chrono_literals;

namespace {

using Turn = LoaderLock::Turn;

constexpr LoaderLock::Place place = {.game = 42, .trampolines = 0x10000000};

/* A lock file of its own for each test. */
class LockFile {
  public:
    LockFile() : path_(std::filesystem::temp_directory_path() / ("ol_lock_" + std::to_string(getpid()))) {
        std::filesystem::remove(path_);
    }
    ~LockFile() { std::filesystem::remove(path_); }
    LockFile(const LockFile &) = delete;
    LockFile &operator=(const LockFile &) = delete;

    [[nodiscard]] const char *path() const { return path_.c_str(); }

  private:
    std::filesystem::path path_;
};

/* Runs `poll` over and over, as the loader that has the lock does, while another one waits for its turn. */
Turn askWhile(const LockFile &file, const std::function<void()> &poll, std::chrono::milliseconds patience = 5s) {
    std::atomic<bool> isDone = false;
    Turn turn = Turn::Free;
    std::thread newcomer([&] {
        LoaderLock lock(file.path());
        turn = lock.waitForTurn(patience);
        isDone = true;
    });
    while (!isDone) {
        poll();
        std::this_thread::sleep_for(1ms);
    }
    newcomer.join();
    return turn;
}

} // namespace

TEST(theFirstLoaderGetsTheLock) {
    const LockFile file;
    LoaderLock lock(file.path());
    CHECK(lock.waitForTurn() == Turn::Free);
    CHECK_EQUAL(lock.lastMenu().game, 0);
    CHECK(!lock.isAsked());
}

TEST(aLoaderThatStillWaitsForTheGameIsNotReplaced) {
    const LockFile file;
    LoaderLock lock(file.path());
    lock.waitForTurn();
    CHECK(LoaderLock(file.path()).waitForTurn() == Turn::Starting);
    CHECK(!lock.isAsked());
}

TEST(aRunningLoaderMakesRoom) {
    const LockFile file;
    LoaderLock lock(file.path());
    lock.waitForTurn();
    lock.tellRunning(place);
    const Turn turn = askWhile(file, [&] {
        if (lock.isAsked()) {
            lock.tellLeaving();
            lock.makeRoom();
        }
    });
    CHECK(turn == Turn::MadeRoom);
    LoaderLock next(file.path());
    CHECK(next.waitForTurn() == Turn::Free);
    CHECK_EQUAL(next.lastMenu().game, 0);
}

TEST(aLoaderWithAnEmptyFileIsTooOld) {
    const LockFile file;
    const int old = open(file.path(), O_CREAT | O_RDWR, 0666);
    CHECK_EQUAL(flock(old, LOCK_EX | LOCK_NB), 0);
    CHECK(LoaderLock(file.path()).waitForTurn() == Turn::TooOld);
    close(old);
}

TEST(anOldLoaderAfterANewOneIsTooOldToo) {
    const LockFile file;
    {
        LoaderLock lock(file.path());
        lock.waitForTurn();
        lock.tellRunning(place);
    }
    const int old = open(file.path(), O_CREAT | O_RDWR, 0666);
    CHECK_EQUAL(flock(old, LOCK_EX | LOCK_NB), 0);
    CHECK(LoaderLock(file.path()).waitForTurn() == Turn::TooOld);
    close(old);
}

TEST(aLoaderThatRefusesStays) {
    const LockFile file;
    LoaderLock lock(file.path());
    lock.waitForTurn();
    lock.tellRunning(place);
    for (const auto &[reason, expected] : {std::pair(LoaderLock::Refusal::NotNow, Turn::NotNow),
                                           std::pair(LoaderLock::Refusal::CodeChanged, Turn::CodeChanged)}) {
        int32_t requests = 0;
        const Turn turn = askWhile(file, [&] {
            if (lock.isAsked()) {
                requests++;
                lock.refuse(reason);
            }
        });
        CHECK(turn == expected);
        CHECK_EQUAL(requests, 1);
        CHECK(!lock.isAsked());
    }
}

TEST(aLoaderThatDoesNotAnswerIsGivenUp) {
    const LockFile file;
    LoaderLock lock(file.path());
    lock.waitForTurn();
    lock.tellRunning(place);
    CHECK(LoaderLock(file.path()).waitForTurn(50ms) == Turn::NotNow);
    CHECK(!lock.isAsked()); /* it took its request back */
}

TEST(aLoaderThatLeavesIsWaitedFor) {
    const LockFile file;
    LoaderLock lock(file.path());
    lock.waitForTurn();
    lock.tellRunning(place);
    lock.tellLeaving();
    const auto start = std::chrono::steady_clock::now();
    const Turn turn = askWhile(
        file,
        [&] {
            if (std::chrono::steady_clock::now() - start > 200ms) {
                lock.makeRoom();
            }
        },
        10ms);
    CHECK(turn == Turn::MadeRoom);
}

/* Only the system lets go of the lock of a loader that crashed. */
TEST(theMenuOfALoaderThatDiedIsKnown) {
    const LockFile file;
    if (const pid_t child = fork(); child == 0) {
        LoaderLock lock(file.path());
        lock.waitForTurn();
        lock.tellRunning(place);
        _exit(0);
    } else {
        waitpid(child, nullptr, 0);
    }
    for (int32_t i = 0; i < 2; i++) { /* also after a loader that did nothing about it */
        LoaderLock lock(file.path());
        CHECK(lock.waitForTurn() == Turn::Free);
        CHECK_EQUAL(lock.lastMenu().game, place.game);
        CHECK_EQUAL(lock.lastMenu().trampolines, place.trampolines);
    }
}
