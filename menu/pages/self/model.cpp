#include "self/model.hpp"

#include "adult/adult.hpp"
#include "common/outfit_queue.hpp"
#include "common/parts.hpp"
#include "common/people.hpp"
#include "common/saved_model.hpp"
#include "misc/mission_list.hpp"
#include "self/body_shape.hpp"
#include "self/body_sliders.hpp"
#include "self/dresser.hpp"
#include "self/others_dresser.hpp"
#include "self/outfits.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"
#include "weapon/carried.hpp"
#include "weapon/weapon.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

/* A model is worn like clothes, and moves with the bones of the player. Those of an animal or of the other sex do not
 * fit: eyes, teeth and belly bulge. So the player gets that whole body instead: see playAsWhole. */
constexpr int32_t modelGroups = peopleGroup::firstAnimals;

bool swapsBody; /* also for people whose model would fit */
bool keepWeapons;
bool keepAfterDeath;
bool keepForGood;
bool keepClothes = true;
bool keepOnMissionRestart = true;

/* --- Weapons --------------------------------------------------------------------------------- */

/* Gives back what a new body does not have any more. */
class WeaponKeeper {
  public:
    void remember() {
        weapons_ = playerLoadout();
        changedAt_ = frameNumber();
    }

    void update() {
        constexpr uint32_t settleFrames = 60;
        if (weapons_.isEmpty() || frameNumber() - changedAt_ < settleFrames) {
            return;
        }
        giveMissingWeapons(weapons_);
        weapons_.clear();
    }

    void forget() { weapons_.clear(); }

  private:
    Loadout weapons_;
    uint32_t changedAt_ = 0;
};

WeaponKeeper weaponKeeper;

/* --- Changes --------------------------------------------------------------------------------- */

Outfit loading; /* empty when nothing loads */
Person wearer;  /* whom it is for */
uint32_t loadStart;
uint64_t ownModel; /* before the first change */

struct Look {
    uint64_t model = 0;
    uint32_t variant = 0;
};

Look wanted; /* what loads */
Look worn;   /* the last change, for wearing it again after a death */

/* Who each character plays as for good, or 0 as themselves. */
namespace chosen {

uint32_t models[characterCount * 2];
uint32_t variants[characterCount];

void put(int32_t character, const Look &look) {
    if (character != noCharacter) {
        const List<uint32_t> all = variants;
        putModel(models, character, look.model);
        all[character] = look.variant;
    }
}

Look at(int32_t character) {
    const List<const uint32_t> all = variants;
    return character == noCharacter ? Look() : Look{.model = modelAt(models, character), .variant = all[character]};
}

void clear() {
    for (int32_t character = 0; character < characterCount; character++) {
        put(character, {});
    }
}

} // namespace chosen

uint32_t changedAt; /* the last change by this page, or 0 */

/* Whether the player's own clothes go on again once their own body is back. */
bool isReturning;
bool isAutoWear; /* re-wearing after a mission/script reset: do not overwrite saved clothes */
Task dressing;
void requestTargetCapture();
void resetTargetCapture();

/* The game goes on calling the player by their own model in most other bodies. */
uint64_t visibleModel() {
    const uint64_t model = Player::current().model();
    return worn.model != 0 && model == ownModel && !isPlayingAsWhole() ? worn.model : model;
}

/* Of the character whose body it is, also while that wears another model or stands around. */
uint64_t characterModel() {
    const uint64_t model = ownBody().model();
    return worn.model != 0 && model == worn.model ? ownModel : model;
}

bool isWearingAnother() {
    return worn.model != 0 && worn.model != ownModel;
}

/* Whoever is in neither of the two known bodies is the other character, in their own. */
void noticeCharacter() {
    const uint64_t model = Player::current().model();
    if (worn.model == 0 || (model != ownModel && model != worn.model)) {
        ownModel = model;
        worn = {};
    }
}

/* Knows a body by its parts, because the model of the player stays the same in most other bodies. */
class OwnBody {
  public:
    void remember() { parts_ = partsOfPlayer(); }

    [[nodiscard]] bool isRemembered() const { return !parts_.isEmpty(); }

    /* Another body may share a few parts. */
    [[nodiscard]] bool isWorn() const {
        const PartList::Parts worn = partsOfPlayer();
        int32_t same = 0;
        for (const uint32_t part : worn) {
            same += parts_.has(part) ? 1 : 0;
        }
        return same * 2 > parts_.size();
    }

    void forget() { parts_.clear(); }

  private:
    static PartList::Parts partsOfPlayer() {
        if (!areKnown(needs<partListNeeds>)) {
            return {};
        }
        const PartList list = PartList::open();
        if (!list) {
            return {};
        }
        list.copyBody(Player::current());
        const PartList::Parts parts = list.parts();
        list.close();
        return parts;
    }

    PartList::Parts parts_;
};

OwnBody ownParts;
OwnBody targetParts;

/* Not as an animal. */
bool isPlayingAsPerson() {
    return isPlayingAsWhole() && !Player::current().isAnimal();
}

/* Returns false when it cannot start now. */
bool wear(uint64_t model, uint32_t variant, bool isAutoRestore = false) {
    if (isPlayingAsWhole() && Player::current().isAnimal()) {
        showProblem("You are an animal. Choose \"Back to my character\" first.");
        return false;
    }
    if (loading || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
        return false;
    }
    wanted = {.model = model, .variant = variant};
    wearer = Player::current();
    isReturning = false;
    isAutoWear = isAutoRestore;
    if (!isPlayingAsWhole()) {
        noticeCharacter();
    }
    loading = Outfit::startLoading(model, variant);
    loadStart = frameNumber();
    if (!loading) {
        showProblem("The game does not have this one.");
        return false;
    }
    return true;
}

void wearOnOwnBody() {
    const bool isNewBody = wanted.model != visibleModel();
    if (isNewBody && visibleModel() == ownModel) {
        rememberClothes();
        ownParts.remember();
    }
    const bool keepSameClothes = keepClothes && wanted.variant == 0 && (isNewBody || isAutoWear);
    if (isReturning) {
        if (keepClothes && hasRememberedGarments() && !dressing &&
            (!targetParts.isRemembered() || targetParts.isWorn())) {
            rememberGarments();
        }
    } else if (!keepSameClothes) {
        forgetRememberedGarments();
    } else if (!dressing && (!isAutoWear || !hasRememberedGarments())) {
        rememberGarments();
    }
    wearer.wear(loading);
    worn = isReturning ? Look() : wanted;
    changedAt = frameNumber();
    dressing.cancel();
    // A new swap cancels the task. A script can also replace the player without going through this page.
    const auto stillWearing = [person = wearer, object = wearer.object(), model = wearer.model()] {
        const Player current = Player::current();
        return current && current == person && current.object() == object && current.model() == model && !loading &&
               !isInAnotherBody() && !isBodyLoading();
    };
    if (isReturning) {
        resetTargetCapture();
        chosen::put(characterOf(ownModel), {});
        dressing = Scheduler::later({.frames = 31}, [stillWearing] {
            if (!stillWearing()) {
                return;
            }
            if (keepClothes && hasRememberedGarments()) {
                wearRememberedGarments(true);
            } else {
                wearRememberedClothes();
            }
        });
    } else {
        requestTargetCapture();
        if (keepSameClothes && hasRememberedGarments()) {
            dressing = Scheduler::later({.frames = 31}, [stillWearing] {
                if (keepClothes && stillWearing()) {
                    wearRememberedGarments(false);
                }
            });
        }
    }
}

void wearLoaded() {
    constexpr uint32_t mostLoadFrames = 300;
    if (!loading) {
        return;
    }
    if (Player::current() != wearer) {
        showProblem("You are somebody else now. Choose again.");
    } else if (loading.isLoaded()) {
        if (keepWeapons) {
            weaponKeeper.remember();
        }
        if (isPlayingAsWhole()) {
            wearer.wear(loading); /* what the own body wears stays as it is */
        } else {
            wearOnOwnBody();
        }
        allowNewOutfit();
    } else if (frameNumber() - loadStart < mostLoadFrames) {
        return;
    } else {
        showProblem("It did not load. Try again.");
    }
    loading.release();
    loading = {};
}

/* The list does not say the sex of most of the story. They share the body of Jason or Lucia, or have their own. */
bool needsWholeBody(uint64_t model) {
    const uint64_t own = characterModel();
    const Sex sex = sexOf(model);
    const bool fits = sex != Sex::Unknown ? sex == sexOf(own) : haveSameBody(model, own);
    return model != own && (swapsBody || !fits) && areKnown(playAsWholeNeeds);
}

Task afterReturn; /* what waits until the player is in their own body */

void becomeWhole(uint64_t model, void (*before)() = nullptr) {
    if (loading || dressing || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
    } else if (playAsWhole(model, before)) {
        afterReturn.cancel();
    }
}

/* The same as wear(), but in the right kind of body. */
void playAs(uint64_t model, uint32_t variant, bool isAutoRestore = false) {
    constexpr uint32_t returnFrames = 31;
    static Look next;
    static bool nextAuto;
    const bool isAnimal = isPlayingAsWhole() && !isPlayingAsPerson();
    if (!isAnimal && needsWholeBody(model)) {
        becomeWhole(model, [] {
            if (keepWeapons) {
                weaponKeeper.remember();
            }
        });
        return;
    }
    afterReturn.cancel();
    if (!isPlayingAsPerson()) {
        wear(model, variant, isAutoRestore);
    } else if (const char *const reason = reasonToStay()) {
        showProblem(reason);
    } else if (loading || isBodyLoading()) {
        showProblem("Wait for the last one to load.");
    } else if (returnToOwnBody()) {
        next = {.model = model, .variant = variant};
        nextAuto = isAutoRestore;
        afterReturn = Scheduler::later({.frames = returnFrames}, [] { wear(next.model, next.variant, nextAuto); });
    }
}

void restore() {
    noticeCharacter();
    if (worn.model == 0) {
        chosen::put(playerCharacter(), {});
        showHelp("You are your own character.");
    } else if (wear(ownModel, 0)) {
        isReturning = worn.model != ownModel;
    }
}

/* From another body, or from another model. */
void bringBack() {
    constexpr uint32_t returnFrames = 31;
    afterReturn.cancel();
    if (!isInAnotherBody()) {
        restore();
        return;
    }
    const int32_t character = characterOf(characterModel());
    if (!returnToOwnBody()) {
        return;
    }
    chosen::put(character, {});
    if (isWearingAnother() && !isPlayerNew()) {
        afterReturn = Scheduler::later({.frames = returnFrames}, restore);
    }
}

bool hasDied;    /* until returnAfterDeath() has put the right body on */
uint64_t diedAs; /* the model of the made person that they were, or 0 */

/* The game may have left the player in the made body, or not. */
void returnFromMadeBody(uint64_t model) {
    const bool keeps = keepAfterDeath || keepForGood;
    if (isPlayingAsPerson() && !keeps) {
        bringBack();
    } else if (!isInAnotherBody() && keeps && !keepForGood) { /* for good, the ModelKeeper does it */
        playAs(model, 0);
    } else if (!isInAnotherBody() && !keeps && isWearingAnother()) {
        restore();
    }
}

/* The game leaves the player in the other body, but may change how it looks. */
void returnAfterDeath() {
    constexpr uint32_t settleFrames = 120;
    static uint32_t backAt;
    const Player player = Player::current();
    if (!player || (worn.model == 0 && diedAs == 0 && !isPlayingAsPerson())) {
        hasDied = false;
        diedAs = 0;
        return;
    }
    if (!player.isAlive()) {
        if (!hasDied) {
            diedAs = isPlayingAsPerson() ? player.model() : 0;
        }
        hasDied = true;
        backAt = frameNumber();
    } else if (hasDied && frameNumber() - backAt > settleFrames && !loading && !isBodyLoading()) {
        if (diedAs != 0 && reasonToStay()) {
            return;
        }
        const uint64_t before = diedAs;
        hasDied = false;
        diedAs = 0;
        if (before != 0) {
            returnFromMadeBody(before);
        } else if (isInAnotherBody()) {
            return; /* what the own body wears can wait */
        } else if (!keepAfterDeath && !keepForGood) {
            if (worn.model != ownModel) {
                restore();
            }
        } else if (player.model() != worn.model) {
            wear(worn.model, worn.variant, true);
        }
    }
}

/* Puts the chosen model on again when the game makes the player anew, such as for a save, the other character, or a
 * mission restart. */
class ModelKeeper {
  public:
    void update() {
        constexpr uint32_t missionPollFrames = 30;
        const Player player = Player::current();
        noticeBody(player);
        if (!keepForGood) {
            chosen::clear();
        }
        if (!keepOnMissionRestart) {
            clearRestart();
        }
        if (!keepForGood && !keepOnMissionRestart) {
            isWaiting_ = false;
            return;
        }
        if (isInAnotherBody()) {
            if (isPlayingAsPerson()) {
                if (keepForGood) {
                    chosen::put(characterOf(characterModel()), {.model = player.model()});
                }
                if (keepOnMissionRestart) {
                    restartLook_ = {.model = player.model()};
                    restartOwnModel_ = characterModel();
                }
            } else if (!isNew_) {
                clearRestart();
            }
        } else if (!isNew_) {
            if (worn.model != 0) {
                const Look keep = worn.model == ownModel ? Look() : worn;
                if (keepForGood) {
                    chosen::put(characterOf(ownModel), keep);
                }
            }
            if (keepOnMissionRestart) {
                if (worn.model != 0 && worn.model != ownModel) {
                    restartLook_ = worn;
                    restartOwnModel_ = ownModel;
                } else {
                    clearRestart();
                }
            }
        }
        if ((!isNew_ || isPlayingAsPerson()) && hasOtherModel() && keepOnMissionRestart &&
            frameNumber() % missionPollFrames == 0 && areKnown(needs<missionNeeds>)) {
            wasMissionRunning_ = isAnyMissionRunning();
        }
        if (!isKeeping()) {
            isWaiting_ = false;
            return;
        }
        if (!isWaiting_) {
            return;
        }
        const Look next = nextLook(player);
        const bool needsFoot = needsWholeBody(next.model);
        const uint32_t settle = wasMissionRunning_ ? missionSettleFrames : settleFrames;
        if (loading || isBodyLoading() || !player || !player.isAlive() || (needsFoot && player.vehicle())) {
            waitStart_ = frameNumber();
        } else if (frameNumber() - waitStart_ > settle) {
            isWaiting_ = false;
            wearChosen();
        }
    }

    void onPlayEnded() {
        wasLoading_ = true;
        changedAt = 0;
        // Do not carry an earlier mission into a regular save load.
        wasMissionRunning_ = keepOnMissionRestart && hasOtherModel() && areKnown(needs<missionNeeds>) &&
                             isAnyMissionRunning();
    }

    void onPlayStarted() {
        if (!wasLoading_) {
            return;
        }
        wasLoading_ = false;
        const Player player = Player::current();
        if (!isWaiting_ && !isInAnotherBody() && nextLook(player).model != 0 && isKeeping()) {
            isNew_ = true;
            isWaiting_ = true;
            waitStart_ = frameNumber();
        }
    }

    void clearRestart() {
        restartLook_ = {};
        restartOwnModel_ = 0;
        wasMissionRunning_ = false;
    }

    void reset() { *this = {}; }

    [[nodiscard]] bool isNew() const { return isNew_; }

  private:
    static constexpr uint32_t settleFrames = 300;
    static constexpr uint32_t missionSettleFrames = 45;

    struct Body {
        Handle handle;
        uintptr_t object = 0;

        friend bool operator==(const Body &a, const Body &b) = default;
    };

    [[nodiscard]] bool isKeeping() const {
        return keepForGood || (keepOnMissionRestart && wasMissionRunning_ && restartLook_.model != 0);
    }

    [[nodiscard]] Look nextLook(const Player &player) const {
        if (keepForGood) {
            return chosen::at(playerCharacter());
        }
        if (keepOnMissionRestart && wasMissionRunning_ && player && player.model() == restartOwnModel_) {
            return restartLook_;
        }
        return {};
    }

    /* A change by this page may give the player a new body as well, which has the right model already.
     * And somebody whom they took over keeps their looks. */
    void noticeBody(const Player &player) {
        constexpr uint32_t ownChangeFrames = 120;
        const Body now = {.handle = player.handle(), .object = player.object()};
        const bool isOwnChange = changedAt != 0 && frameNumber() - changedAt < ownChangeFrames;
        if (isInAnotherBody()) {
            waitStart_ = frameNumber();
            return; /* their own body is still the same one when they come back */
        }
        if (isOwnChange) {
            isNew_ = false;
            isWaiting_ = false;
        } else if (now != body_) {
            isNew_ = true;
            isWaiting_ = true;
            waitStart_ = frameNumber();
        }
        body_ = now;
    }

    void wearChosen() {
        const Look look = nextLook(Player::current());
        // A mission can end between the last poll and the player being recreated.
        const bool restore = keepForGood || (areKnown(needs<missionNeeds>) && isAnyMissionRunning());
        clearRestart();
        if (restore && look.model != 0) {
            worn = {};
            playAs(look.model, look.variant, true);
        }
    }

    Body body_;
    Look restartLook_;
    uint64_t restartOwnModel_ = 0;
    bool isNew_ = false; /* the game made it, and nobody changed it since */
    bool isWaiting_ = false;
    bool wasLoading_ = false;
    bool wasMissionRunning_ = false;
    uint32_t waitStart_ = 0;
};

ModelKeeper modelKeeper;

/* The game always dresses the player as their own character, such as in a shop, at a closet, on a mission restart, or
 * on the way out of a home. Puts the other model on again after that. */
class DressKeeper {
  public:
    void update() {
        constexpr uint32_t framesBetween = 15;
        constexpr uint32_t settleFrames = 60;
        constexpr uint32_t captureWaitFrames = 15;
        constexpr uint32_t captureTimeoutFrames = 180;
        if (frameNumber() % framesBetween != 0) {
            return;
        }
        if (!isWearingAnother() || modelKeeper.isNew()) {
            wasAnother_ = false;
            return;
        }
        if (isBusy()) {
            dressedAt_ = frameNumber();
            return;
        }
        if (dresser.changes() != lastDresserChanges_) {
            lastDresserChanges_ = dresser.changes();
            if (keepClothes && (!targetParts.isRemembered() || targetParts.isWorn())) {
                rememberGarments();
            }
        }
        if (bodyShapeChanges() != lastBodyChanges_) {
            lastBodyChanges_ = bodyShapeChanges();
            needsCapture_ = true;
            captureStarted_ = frameNumber();
        }
        if (needsCapture_) {
            const uint32_t waited = frameNumber() - captureStarted_;
            if (waited >= captureWaitFrames && (!ownParts.isRemembered() || !ownParts.isWorn())) {
                targetParts.remember();
                if (targetParts.isRemembered()) {
                    needsCapture_ = false;
                    wasAnother_ = true;
                    dressedAt_ = frameNumber();
                }
            }
            if (needsCapture_ && waited >= captureTimeoutFrames) {
                // Fall back to detecting the original body. Never re-arm on a failed wear.
                clearTarget();
                wasAnother_ = false;
            }
            return;
        }
        const bool wasReplaced = targetParts.isRemembered() ? !targetParts.isWorn() : ownParts.isWorn();
        if (!wasReplaced) {
            wasAnother_ = true;
            dressedAt_ = frameNumber();
        } else if (wasAnother_ && frameNumber() - dressedAt_ >= settleFrames) {
            wasAnother_ = false;
            if (!keepClothes) {
                rememberClothes();
            }
            wear(worn.model, worn.variant, true);
        }
    }

    void expectTarget() {
        needsCapture_ = true;
        captureStarted_ = frameNumber();
        lastDresserChanges_ = dresser.changes();
        lastBodyChanges_ = bodyShapeChanges();
        targetParts.forget();
    }

    void clearTarget() {
        needsCapture_ = false;
        targetParts.forget();
    }

    void reset() { *this = {}; }

  private:
    static bool isBusy() {
        const Player player = Player::current();
        return loading || isBodyLoading() || hasDied || isInAnotherBody() || dressing || Clothes::isChanging() ||
               dresser.isWaiting() || isChangingBody() || !player || !player.isAlive() ||
               (needsWholeBody(worn.model) && player.vehicle()) ||
               (menu::natives::playerHasControl.isKnown() && !menu::natives::playerHasControl.call<bool>(0));
    }

    bool wasAnother_ = false; /* since the last change */
    bool needsCapture_ = false;
    uint32_t captureStarted_ = 0;
    uint32_t dressedAt_ = 0;
    uint32_t lastDresserChanges_ = 0;
    uint32_t lastBodyChanges_ = 0;
};

DressKeeper dressKeeper;

void requestTargetCapture() {
    dressKeeper.expectTarget();
}

void resetTargetCapture() {
    dressKeeper.clearTarget();
}

/* The player gets their own body back when they switch the whole bodies off. "Disable all mods" does not tell, so this
 * looks at the switch in every frame. */
class SwapSwitch {
  public:
    void update() {
        const bool isOff = wasOn_ && !swapsBody;
        wasOn_ = swapsBody;
        if (isOff) {
            cancelBody();
        }
        isDue_ = (isDue_ || isOff) && !swapsBody && isPlayingAsPerson();
        if (!isDue_) {
            return;
        }
        if (const char *const reason = reasonToStay(); !reason) {
            isDue_ = false;
            bringBack();
        } else if (isOff) {
            showProblem(reason);
        }
    }

    void reset() { *this = {}; }

  private:
    bool wasOn_ = false;
    bool isDue_ = false; /* as soon as they can */
};

SwapSwitch swapSwitch;

bool isStopping; /* for the next build of the menu */

void frame() {
    wearLoaded();
    weaponKeeper.update();
    returnAfterDeath();
    modelKeeper.update();
    dressKeeper.update();
    swapSwitch.update();
}

void reset() {
    isStopping = false;
    loading = {};
    dressing.cancel();
    ownModel = 0;
    worn = {};
    changedAt = 0;
    isAutoWear = false;
    weaponKeeper.forget();
    modelKeeper.reset();
    dressKeeper.reset();
    swapSwitch.reset();
    ownParts.forget();
    targetParts.forget();
    hasDied = false;
    diedAs = 0;
    afterReturn = {};
}

constexpr Events events = {
    .playStarted = [] { modelKeeper.onPlayStarted(); },
    .playEnded =
        [] {
            if (loading) {
                loading.release();
                loading = {};
            }
            dressing.cancel();
            hasDied = false;
            diedAs = 0;
            modelKeeper.onPlayEnded();
        },
};

void chooseRandom() {
    playAs(randomModel(peopleGroups[randomBelow(modelGroups)]), 0);
}

/* --- Model Changer --------------------------------------------------------------------------- */

LastUsed lastCharacters;

void choose(const CatalogEntry &entry) {
    lastCharacters.add(entry);
    if (isAnimalModel(entry.id)) {
        becomeWhole(entry.id);
    } else {
        playAs(entry.id, 0);
    }
}

void goBack() {
    const bool isCancelled = cancelBody();
    const char *const reason = isPlayingAsWhole() ? reasonToStay() : nullptr;
    if (reason) {
        showProblem(reason);
    } else if (isCancelled && !hasOtherModel()) {
        chosen::put(playerCharacter(), {});
        modelKeeper.clearRestart();
        showHelp("The change is cancelled.");
    } else {
        modelKeeper.clearRestart();
        bringBack();
    }
}

/* The next build of the menu does not know the player's own model and clothes. */
bool stop() {
    cancelBody();
    if (loading || afterReturn || dressing) {
        return false;
    }
    const bool isOther = isInAnotherBody() || (isWearingAnother() && !modelKeeper.isNew());
    if (isStopping || !isOther) {
        return true;
    }
    if (isPlayingAsWhole() && !Player::current().isAlive()) {
        return false; /* the game is still busy with their death */
    }
    isStopping = true;
    bringBack();
    return false;
}

extern Page modelsPage;

void openModels(const Page & /*page*/) {
    static Catalog models;
    models = {
        .groups = {peopleGroups.begin(), areKnown(playAsWholeNeeds) ? peopleGroups.size() : modelGroups},
        .choose = choose,
        .areNames = true,
        .lastUsed = &lastCharacters,
        .gameNameOf = guideNameOf,
    };
    models.open(modelsPage);
}

Page modelsPage = {.title = "Choose a character", .opened = openModels, .keepsRows = true};

/* --- Favourites ------------------------------------------------------------------------------ */

/* Models in the settings. The free places are at the end. */
namespace favourites {

constexpr int32_t most = 24;

uint32_t numbers[most * 2];

uint64_t at(int32_t place) {
    return modelAt(numbers, place);
}

void put(int32_t place, uint64_t model) {
    putModel(numbers, place, model);
}

int32_t size() {
    int32_t used = 0;
    while (used < most && at(used) != 0) {
        used++;
    }
    return used;
}

/* The place of a model, or the size when it is not there. */
int32_t find(uint64_t model) {
    int32_t place = 0;
    while (place < size() && at(place) != model) {
        place++;
    }
    return place;
}

/* Returns false when it is full. */
bool add(uint64_t model) {
    const int32_t place = size();
    if (place == most) {
        return false;
    }
    put(place, model);
    return true;
}

void remove(int32_t place) {
    const int32_t last = size() - 1;
    for (int32_t i = place; i < last; i++) {
        put(i, at(i + 1));
    }
    put(last, 0);
}

} // namespace favourites

void writeMyModel(TextWriter &out) {
    if (const char *const name = personName(visibleModel())) {
        out.append(name);
    }
}

const char *nameOfModel(uint64_t model) {
    for (const CatalogGroup &group : peopleGroups) {
        for (const CatalogEntry &entry : group.entries) {
            if (entry.id == model) {
                return entry.name;
            }
        }
    }
    return "Without a name";
}

void changeFavourite() {
    const uint64_t model = visibleModel();
    const int32_t place = favourites::find(model);
    if (place < favourites::size()) {
        favourites::remove(place);
        showHelp("It is not a favourite any more.");
    } else {
        if (favourites::add(model)) {
            showHelp("It is a favourite now.");
        } else {
            showProblem("There is no room for more favourites.");
        }
    }
}

extern Page favouritesPage;

void openFavourites(const Page & /*page*/) {
    static CatalogEntry entries[favourites::most];
    static CatalogGroup group;
    static Catalog catalog;
    const int32_t size = favourites::size();
    for (int32_t i = 0; i < size; i++) {
        entries[i] = {.name = nameOfModel(favourites::at(i)), .id = favourites::at(i)};
    }
    group.entries = {entries, size};
    catalog = {
        .groups = {&group, 1},
        .choose = choose,
        .areNames = true,
    };
    catalog.openGroup(favouritesPage, 0);
    if (size == 0) {
        showProblem("You have no favourite characters yet.");
    }
}

Page favouritesPage = {.title = "Favourite characters", .opened = openFavourites};

/* --- Game Ready Outfits ---------------------------------------------------------------------- */

extern Page outfitsPage;

uint64_t dressedModel;

void wearReadyMade(const CatalogEntry &entry) {
    const auto variant = static_cast<uint32_t>(entry.id);
    if (who::isPlayer()) {
        wear(dressedModel, variant);
        return;
    }
    bool isAnyDressed = false;
    for (const Person &person : who::others()) {
        isAnyDressed |= othersDresser.wear(person, variant);
    }
    if (!isAnyDressed) {
        showProblem("Nobody you chose has these clothes.");
    }
}

/* The ones that the model of the player has, or the everyday ones of the first of the others. */
void openOutfits(const Page & /*page*/) {
    static CatalogEntry variants[Catalog::mostEntries];
    static CatalogGroup group;
    static Catalog outfits;
    int32_t size = 0;
    const bool isAboutPlayer = who::isPlayer();
    dressedModel = isAboutPlayer ? visibleModel() : who::first().model();
    for (const OutfitName &outfit : outfitNames) {
        const bool isOffered = isAboutPlayer || isEverydayOutfit(outfit.name);
        if (isOffered && size < count(variants) && Outfit::exists(dressedModel, outfit.variant)) {
            variants[size++] = {.name = outfit.name, .id = outfit.variant};
        }
    }
    group.entries = {variants, size};
    outfits = {
        .groups = {&group, 1},
        .choose = wearReadyMade,
        .areNames = true,
    };
    outfits.openGroup(outfitsPage, 0);
}

Page outfitsPage = {.title = "Ready-made outfits", .opened = openOutfits};

/* --- The page -------------------------------------------------------------------------------- */

const Setting settings[] = {
    {"swap_body", swapsBody, false},
    {"keep_clothes", keepClothes, true},
    {"keep_on_mission_restart", keepOnMissionRestart, true},
    {"favourite_models", favourites::numbers},
    {"last_characters", lastCharacters.numbers()},
    {"keep_weapons", keepWeapons, true},
    {"keep_model", keepAfterDeath, false},
    {"keep_model_for_good", keepForGood, false},
    {"chosen_models", chosen::models},
    {"chosen_variants", chosen::variants},
};

constexpr const OffsetId *modelNeeds = needs<outfitNeeds>;

constexpr Item bodyAndOutfitItems[] = {
    who::forPlayer(Submenu("Body shape", bodyShapePage).about("Fat, muscles and size of each part of the body")),
    who::forEverybody(Submenu("Ready-made outfits", outfitsPage)
                          .needs(modelNeeds)
                          .about("Complete outfits that the game has for this character")),
};

constexpr Item resetOutfitItems[] = {
    who::forPlayer(Action("Reset my outfit", [] { wear(visibleModel(), 0); })
                       .needs(modelNeeds)
                       .about("Puts on the first outfit of your character")),
};

constexpr Item modelItems[] = {
    Submenu("Choose a character", modelsPage)
        .foundBy("model ped swap")
        .shows(writeMyModel)
        .needs(modelNeeds)
        .about("Play as other people or animals; your own body may stay where it is"),
    Submenu("Favourite characters", favouritesPage)
        .foundBy("models")
        .needs(modelNeeds)
        .about("Those you added with the last row of this list"),
    Action("Random character", chooseRandom)
        .foundBy("model")
        .needs(modelNeeds)
        .about("Any person or animal of the game"),
    Action("Back to my character", goBack)
        .needs(modelNeeds)
        .about("Also gives back the clothes from before, and stops a body that still loads"),
    Action("Add or remove as favourite", changeFavourite).about("The character that you are now"),
};

constexpr Item modelOptionItems[] = {
    Toggle("Swap the whole body", swapsBody)
        .needs(playAsWholeNeeds)
        .about("Your own body stays behind. Switch it off before a mission or to change between Jason and Lucia"),
    Toggle("Keep my clothes", keepClothes)
        .needs(needs<outfitNeeds, Clothes::needs>)
        .about("Keeps your clothes on when you change to another character with the same body"),
    Toggle("Keep on mission restart", keepOnMissionRestart)
        .needs(modelNeeds)
        .about("Keeps your chosen character if restarting a mission resets you back to your own"),
    Toggle("Keep my weapons in a new body", keepWeapons)
        .needs(needs<carriedNeeds, Inventory::weaponNeeds>)
        .about("Gives back the weapons that a new body does not have"),
    Toggle("Stay this character after death", keepAfterDeath)
        .foundBy("keep model")
        .needs(needs<outfitNeeds, natives::entityHealth>)
        .about("When this is off, you are your own character again after you die"),
    Toggle("Always play as this character", keepForGood)
        .foundBy("keep model")
        .needs(needs<outfitNeeds, natives::entityHealth, addresses::entityObject>)
        .about("You also get it back after loading a save; Jason and Lucia each have their own"),
};

} // namespace

bool hasOtherModel() {
    return isWearingAnother() || isInAnotherBody();
}

bool isPlayerNew() {
    return modelKeeper.isNew() && !isInAnotherBody();
}

bool isChangingModel() {
    return static_cast<bool>(loading) || static_cast<bool>(dressing) || isBodyLoading();
}

const Feature modelFeature = {.settings = settings, .init = reset, .frame = frame, .events = &events, .stop = stop};

const Rows bodyAndOutfitRows = bodyAndOutfitItems;
const Rows resetOutfitRows = resetOutfitItems;
const Rows modelRows = modelItems;
const Rows modelOptionRows = modelOptionItems;
