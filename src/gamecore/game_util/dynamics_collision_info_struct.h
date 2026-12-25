#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/collision/collision_finder_hit_struct.h"

namespace gamecore {

// The 0x60-byte record GAMEUTIL_set_data_by_dynamics_collision_info fills (CameraTargetVisibility::collisionInfo,
// collisionInfoB0): the copied dynamics, its point on the last plane, and the offset between the two.
struct DynamicsCollisionInfo {  // guess
    std::int32_t state;         // 1 when the offset is nearly zero, else 2  // guess
    std::uint8_t pad04[0xC];
    ::manager::CollisionFinderHit dynamics;  // guess
    float pointOnLastPlane[4];               // guess
    float offsetFromPlane[4];                // guess
};
static_assert(offsetof(DynamicsCollisionInfo, state) == 0x0);
static_assert(offsetof(DynamicsCollisionInfo, dynamics) == 0x10);
static_assert(offsetof(DynamicsCollisionInfo, pointOnLastPlane) == 0x40);
static_assert(offsetof(DynamicsCollisionInfo, offsetFromPlane) == 0x50);
static_assert(sizeof(DynamicsCollisionInfo) == 0x60);
// DynamicsCollisionInfo::state as GAMEUTIL_reset_collision_info (0) and GAMEUTIL_set_data_by_dynamics_collision_info
// (1 or 2, by GAMEUTIL_is_nearly_equal_zero3D of offsetFromPlane) write it.
enum DynamicsCollisionInfoState : std::int32_t {
    kDynCollisionInfoReset = 0,
    kDynCollisionInfoOnPlane = 1,
    kDynCollisionInfoOffPlane = 2,
};

}  // namespace gamecore
