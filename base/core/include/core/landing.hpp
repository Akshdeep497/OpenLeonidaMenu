#pragma once

#include "ol/vehicle_room.hpp"

/* Where a vehicle comes down after a teleport, or when it is new. */

namespace ol {

/* Whether something solid is where a vehicle would be. In that case `ground` is below the place. */
bool isBlocked(const Vehicle &vehicle, const Vec3 &position, const Vec3 &forward, Vec3 &ground);

/* Looks for the nearest place where a vehicle can stand, a few places in every frame. A place in the open is better
 * than one under a low roof. */
class LandingSearch {
  public:
    enum class Result : uint8_t { Looking, Found, Nothing };

    void start(const Vehicle &vehicle, const Vec3 &ground, const Vec3 &forward);
    Result update();

    [[nodiscard]] const VehicleSize &size() const { return size_; }
    [[nodiscard]] const VehiclePose &pose() const { return pose_; } /* once it is found */

  private:
    [[nodiscard]] bool findSpot(int32_t number, Vec3 &spot) const;
    [[nodiscard]] bool fitsAt(const Vec3 &spot, VehiclePose &pose) const;

    Vehicle vehicle_;
    VehicleSize size_;
    VehiclePose wish_;
    VehiclePose pose_;
    int32_t next_ = 0;
    bool hasCovered_ = false; /* the pose is under a roof */
};

/* The ground may load only after a vehicle has fallen through it. This puts it back up, for some seconds and while the
 * player is in it. */
class FallGuard {
  public:
    void start(const Vehicle &vehicle, const Vec3 &place);
    void stop() { vehicle_ = {}; }

    /* Call it every frame. */
    void update();

  private:
    Vehicle vehicle_;
    Vec3 place_;
    uint32_t since_ = 0; /* a paced frame */
};

} // namespace ol
