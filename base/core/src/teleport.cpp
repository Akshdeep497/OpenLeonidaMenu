#include "core/teleport.hpp"

#include "core/landing.hpp"
#include "core/rig.hpp"
#include "ol/angle.hpp"
#include "ol/feedback.hpp"
#include "ol/game.hpp"
#include "ol/motion.hpp"
#include "ol/player.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr float sceneRadius = 20.0F;
constexpr float sky = 1000.0F;       /* above everything, to look for the ground */
constexpr float highAbove = 100.0F;  /* no ground to wait for */
constexpr float aboveGround = 1.0F;  /* the middle of a person */
constexpr float floorReach = 3.0F;   /* how far below the position a floor may be */
constexpr uint32_t firstLook = 15;   /* frames, so that results from before do not count */
constexpr uint32_t mostFrames = 180; /* for the world to load */
constexpr uint32_t mostFloorFrames = 300;

/* The world only loads near the height that is asked for. While there is no ground, look for it at these too. */
constexpr float lowestGround = -100.0F;
constexpr float otherHeights[] = {200.0F, 400.0F, 0.0F};
constexpr uint32_t framesPerHeight = mostFloorFrames / (count(otherHeights) + 1);

/* Holds the player still while the world loads, and lets go at the target. */
class Teleport {
  public:
    bool start(const Vec3 &target, Arrival arrival) {
        const Player player = Player::current();
        const Vehicle vehicle = player.vehicle();
        if (isRunning_ || !player.handle()) {
            return false;
        }
        vehicle_ = vehicle.handle() && standsOnWheels(static_cast<VehicleModel>(vehicle.model())) ? vehicle : Vehicle();
        moved_ = vehicle.handle() ? Entity(vehicle) : Entity(player);
        origin_ = moved_.position();
        forward_ = moved_.forward();
        target_ = target;
        arrival_ = arrival;
        started_ = pacedFrames();
        isRunning_ = true;
        fallGuard_.stop();
        rig_.start(vehicle);
        isLettingGo_ = rig_.isLettingGo();
        if (!isLettingGo_) {
            begin();
        }
        return true;
    }

    bool startBack() { return hasLast_ && start(last_, Arrival::Exact); }

    void update() {
        const uint32_t waited = pacedFrames() - started_;
        if (fallGuard_.update()) {
            rig_.follow();
        }
        rig_.update();
        if (isRunning_ && isLettingGo_) {
            waitForRig(waited);
            return;
        }
        if (!isRunning_ || waited < firstLook) {
            return;
        }
        if (isLooking_) {
            lookForRoom();
        } else if (arrival_ == Arrival::Nearby && vehicle_ && areKnown(needs<rayNeeds>)) {
            waitForStreet(waited);
        } else if (arrival_ == Arrival::OnFloor) {
            waitForFloor(waited);
        } else {
            waitForGround(waited);
        }
    }

    void reset() {
        isRunning_ = false;
        hasLast_ = false;
        fallGuard_.stop();
        rig_ = {};
    }

    void stop() {
        if (isRunning_) {
            target_ = origin_;
            finish();
            rig_.land();
        }
    }

    [[nodiscard]] bool isRunning() const { return isRunning_; }

    /* A frozen player still falls on firmware 14.42, and some seconds of that kill. */
    void stopFall() const {
        if (isRunning_ && natives::entitySetVelocity.isKnown()) {
            moved_.setVelocity({});
            rig_.stopFall();
        }
    }

  private:
    void begin() {
        isLettingGo_ = false;
        started_ = pacedFrames();
        groundSince_ = 0;
        isLooking_ = false;
        heightsTried_ = 0;
        moved_.setFrozen(true);
        rig_.hold();
        if (arrival_ == Arrival::Ground && target_.z < lowestGround) {
            target_.z = 0.0F;
        }
        load();
        if (arrival_ == Arrival::OnFloor) {
            place();
        }
    }

    /* A frozen vehicle may never let go of its trailer. */
    void waitForRig(uint32_t waited) {
        constexpr uint32_t longest = 15;
        if (!rig_.isLettingGo() || waited > longest) {
            begin();
        }
    }

    /* Below the place itself, as a roof above it or the sea may load before the ground. */
    void waitForStreet(uint32_t waited) {
        constexpr Vec3 above = {.z = 0.5F};
        constexpr Vec3 below = {.z = 3.5F};
        constexpr uint32_t framesForWalls = 10; /* they may load after the ground */
        RayEnd ground;
        if (!castRay(target_ + above, target_ - below, RayKind::World, vehicle_, ground) || !ground.hit) {
            groundSince_ = waited;
            if (waited > mostFrames) {
                arrive();
            }
        } else if (waited - groundSince_ >= framesForWalls) {
            startLooking(ground.position);
        }
    }

    [[nodiscard]] LandingWish wishFor(const Vec3 &place) const {
        return {.size = VehicleSize(vehicle_), .ignored = vehicle_, .place = place, .forward = forward_, .from = place};
    }

    void startLooking(const Vec3 &ground) {
        constexpr Vec3 overTheKerb = {.z = 0.7F};
        LandingWish wish = wishFor(ground);
        wish.from += overTheKerb;
        search_.start(wish);
        isLooking_ = true;
        lookForRoom();
    }

    void lookForRoom() {
        const LandingSearch::Result result = search_.update();
        if (result == LandingSearch::Result::Looking) {
            return;
        }
        if (result == LandingSearch::Result::Nothing) {
            arrive();
            return;
        }
        constexpr Vec3 above = {.z = 0.3F};
        const VehiclePose &pose = search_.pose();
        target_ = search_.size().positionIn(pose) + above;
        forward_ = pose.forward;
        arrive(&pose);
    }

    void arriveUnlessBlocked() {
        if (LandingWish wish = wishFor(target_); vehicle_ && isBlocked(wish)) {
            startLooking(wish.place);
        } else {
            arrive();
        }
    }

    void waitForFloor(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow(target_, height) && height > target_.z - floorReach) {
            arrive();
        } else if (waited > mostFloorFrames) {
            goBack();
        }
    }

    void waitForGround(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow({.x = target_.x, .y = target_.y, .z = sky}, height)) {
            if (arrival_ == Arrival::Ground) {
                target_.z = height + aboveGround;
            }
            arriveUnlessBlocked();
        } else if (arrival_ == Arrival::Ground) {
            lookElsewhere(waited);
        } else if (waited > mostFrames || target_.z > origin_.z + highAbove) {
            arriveUnlessBlocked();
        }
    }

    void lookElsewhere(uint32_t waited) {
        if (waited > mostFloorFrames) {
            goBack();
        } else if (heightsTried_ < count(otherHeights) &&
                   waited >= framesPerHeight * static_cast<uint32_t>(heightsTried_ + 1)) {
            target_.z = List<const float>(otherHeights)[heightsTried_++];
            load();
        }
    }

    void load() const {
        natives::sceneFocus.call(target_, 0, 0);
        natives::sceneLoad.call(target_, sceneRadius, 1);
    }

    /* The game ties a person who stands still to what is below them, and would move them back onto it. */
    void loosen() const {
        if (natives::entityDetach.isKnown() && moved_ == Entity(Player::current())) {
            natives::entityDetach.call(moved_, true, true);
        }
    }

    void place() const {
        loosen();
        natives::entitySetPosition.call(moved_, target_, headingOf(forward_.x, forward_.y), 0, 0, 0, 0);
    }

    /* With a pose for a vehicle that stands on the ground. */
    void arrive(const VehiclePose *pose = nullptr) {
        last_ = origin_;
        hasLast_ = true;
        finish();
        if (pose) {
            putVehicle(vehicle_, search_.size(), *pose, true);
        }
        rig_.land();
        fallGuard_.start(vehicle_, target_);
    }

    void goBack() {
        target_ = origin_;
        finish();
        rig_.land();
        showProblem("There is nothing to stand on there.");
    }

    void finish() {
        place();
        stopFall();
        moved_.setFrozen(false);
        natives::sceneStop.call();
        natives::focusClear.call();
        isRunning_ = false;
    }

    bool isRunning_ = false;
    bool hasLast_ = false;
    bool isLettingGo_ = false; /* of what the vehicle tows */
    bool isLooking_ = false;   /* for room */
    Arrival arrival_ = Arrival::Exact;
    uint32_t started_ = 0;
    uint32_t groundSince_ = 0; /* frames after the start */
    int32_t heightsTried_ = 0;
    Entity moved_;    /* the player or their vehicle */
    Vehicle vehicle_; /* empty when it needs no room */
    Vec3 forward_;
    Vec3 origin_;
    Vec3 target_;
    Vec3 last_; /* where the last one that arrived started */
    LandingSearch search_;
    Rig rig_;
    FallGuard fallGuard_;
};

Teleport teleporter;

} // namespace

bool Player::teleport(const Vec3 &position, Arrival arrival) {
    return teleporter.start(position, arrival);
}

bool Player::teleportBack() {
    return teleporter.startBack();
}

bool Player::isTeleporting() {
    return teleporter.isRunning();
}

void updateTeleport() {
    teleporter.stopFall();
    teleporter.update();
}

void resetTeleport() {
    teleporter.reset();
}

void stopTeleport() {
    teleporter.stop();
}

} // namespace ol
