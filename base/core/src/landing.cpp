#include "core/landing.hpp"

#include "ol/angle.hpp"
#include "ol/game.hpp"
#include "ol/motion.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

constexpr Vec3 overTheKerb = {.z = 0.7F};
constexpr float ringDistances[] = {2.5F, 5.0F, 7.5F, 10.0F, 13.0F, 16.0F, 20.0F, 25.0F}; /* metres */
constexpr int32_t ways = 12;                                                             /* around the place */
constexpr int32_t mostSpots = 1 + (count(ringDistances) * ways);

Vec3 turned(const Vec3 &way, float angle) {
    const float sine = sin(angle);
    const float cosine = cos(angle);
    return {.x = (way.x * cosine) - (way.y * sine), .y = (way.x * sine) + (way.y * cosine)};
}

/* Level, and to the north when it points straight up. */
VehiclePose poseOn(const Vec3 &ground, const Vec3 &forward) {
    const Vec3 level = forward.horizontal().normalized();
    const Vec3 front = level.lengthSquared() > 0.0F ? level : Vec3{.y = 1.0F};
    return {.ground = ground, .forward = front, .right = {.x = front.y, .y = -front.x}};
}

bool meetsWorld(const Vec3 &from, const Vec3 &to, const Entity &ignored) {
    RayEnd end;
    return castRay(from, to, RayKind::World, ignored, end) && end.hit;
}

/* A door mostly has one, and so has the inside of a shop. */
bool isUnderRoof(const VehiclePose &pose, const Entity &ignored) {
    constexpr Vec3 lowRoof = {.z = 4.5F};
    return meetsWorld(pose.ground + overTheKerb, pose.ground + lowRoof, ignored);
}

bool isLevel(const VehiclePose &pose, float bump) {
    constexpr float steepest = 0.25F; /* a quarter of a metre up on each metre */
    constexpr float highestBump = 0.15F;
    return __builtin_fabsf(pose.forward.z) < steepest && __builtin_fabsf(pose.right.z) < steepest && bump < highestBump;
}

} // namespace

bool isBlocked(const Vehicle &vehicle, const Vec3 &position, const Vec3 &forward, Vec3 &ground) {
    constexpr float mayTouch = 0.3F; /* metres */
    constexpr Vec3 reach = {.z = 3.0F};
    const VehicleSize size(vehicle);
    RayEnd below;
    if (!size || !castRay(position, position - reach, RayKind::World, vehicle, below) || !below.hit) {
        return false;
    }
    ground = below.position;
    VehiclePose pose = poseOn(ground, forward);
    float bump = 0.0F;
    lieOnGround(pose, size, vehicle, bump);
    return !size.without(mayTouch).fitsIn(pose, vehicle);
}

/* --- The search ------------------------------------------------------------------------------ */

void LandingSearch::start(const Vehicle &vehicle, const Vec3 &ground, const Vec3 &forward) {
    vehicle_ = vehicle;
    size_ = VehicleSize(vehicle);
    wish_ = poseOn(ground, forward);
    next_ = 0;
    hasCovered_ = false;
}

LandingSearch::Result LandingSearch::update() {
    constexpr int32_t spotsPerFrame = 4;
    if (!size_) {
        return Result::Nothing;
    }
    for (int32_t i = 0; i < spotsPerFrame && next_ < mostSpots; i++) {
        Vec3 spot;
        VehiclePose pose;
        if (!findSpot(next_++, spot) || !fitsAt(spot, pose)) {
            continue;
        }
        if (!isUnderRoof(pose, vehicle_)) {
            pose_ = pose;
            return Result::Found;
        }
        if (!hasCovered_) {
            pose_ = pose;
            hasCovered_ = true;
        }
    }
    if (next_ < mostSpots) {
        return Result::Looking;
    }
    return hasCovered_ ? Result::Found : Result::Nothing;
}

/* On the ground around the wish, with no wall in between: behind one there may be a room, or nothing at all. */
bool LandingSearch::findSpot(int32_t number, Vec3 &spot) const {
    constexpr float carLength = 4.0F; /* half of a long one */
    constexpr float farthest = 2.0F;  /* times as far for a plane */
    if (number == 0) {
        spot = wish_.ground;
        return true;
    }
    const float scale = clamp(size_.halfLength() / carLength, 1.0F, farthest);
    const float distance = List<const float>(ringDistances)[(number - 1) / ways] * scale;
    const float angle = static_cast<float>((number - 1) % ways) * (fullTurn / static_cast<float>(ways));
    const Vec3 start = wish_.ground + overTheKerb;
    spot = alongGround(start, turned(wish_.forward, angle) * distance);
    return !meetsWorld(start, spot + overTheKerb, vehicle_) && findGround(spot, vehicle_, spot);
}

bool LandingSearch::fitsAt(const Vec3 &spot, VehiclePose &pose) const {
    constexpr float turns[] = {0.0F, 90.0F * degree, 45.0F * degree, -45.0F * degree};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const float turn : turns) {
        float bump = 0.0F;
        pose = poseOn(spot, turned(wish_.forward, turn));
        if (lieOnGround(pose, size_, vehicle_, bump) && isLevel(pose, bump) && size_.fitsIn(pose, vehicle_)) {
            return true;
        }
    }
    return false;
}

/* --- After it ------------------------------------------------------------------------------- */

void FallGuard::start(const Vehicle &vehicle, const Vec3 &place) {
    vehicle_ = vehicle;
    place_ = place;
    since_ = pacedFrames();
}

void FallGuard::update() {
    constexpr uint32_t longest = 150;      /* frames */
    constexpr float slowestFall = 4.0F;    /* metres per second */
    constexpr Vec3 above = {.z = 1.5F};    /* of the place */
    constexpr Vec3 overRoof = {.z = 2.0F}; /* of the vehicle */
    if (!vehicle_) {
        return;
    }
    if (pacedFrames() - since_ > longest) {
        stop();
        return;
    }
    const Vec3 velocity = vehicle_.velocity();
    const bool isFalling = -velocity.z > slowestFall && -velocity.z > velocity.horizontalLength();
    if (!isFalling || Player::current().vehicle() != vehicle_) {
        return;
    }
    const Vec3 position = vehicle_.position();
    const Vec3 from = Vec3{.x = position.x, .y = position.y, .z = place_.z} + above;
    const Vec3 to = position + overRoof;
    RayEnd ground;
    if (from.z <= to.z || !castRay(from, to, RayKind::World, vehicle_, ground) || !ground.hit) {
        return;
    }
    putVehicle(vehicle_, VehicleSize(vehicle_), poseOn(ground.position, vehicle_.forward()), true);
    vehicle_.setVelocity({});
    vehicle_.setSpin(Vec3{});
}

} // namespace ol
