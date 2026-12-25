#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// GameCamera +0x10. constructor_camera_etc_condition clears it; doit_camera_etc_condition and
// camConditionGroundRaycast fill it.
struct CameraEtcCondition {
    std::int32_t offGround;      // camConditionGroundRaycast: the drop ray found no ground  // guess
    std::int32_t leaveHit;       // a leave-collision attribute was hit; leaveHitPos holds the hit  // guess
    std::int32_t postBossDeadPlayable;
    std::int32_t horseOnGround;  // GAMEUTIL_is_horse_obj_contact_ground  // guess
    std::int32_t onBossCamColl;  // guess
    std::uint8_t pad14[0xC];
    float leaveHitPos[4];       // guess
    std::int32_t leavePosUsed;  // set when the camera took leaveHitPos; blocks the warp  // guess
    float leaveHoldTime;        // seconds held on a parent collision; reset at 30  // guess
    std::uint8_t pad38[0x8];
};
static_assert(offsetof(CameraEtcCondition, offGround) == 0x0);
static_assert(offsetof(CameraEtcCondition, leaveHit) == 0x4);
static_assert(offsetof(CameraEtcCondition, postBossDeadPlayable) == 0x8);
static_assert(offsetof(CameraEtcCondition, horseOnGround) == 0xC);
static_assert(offsetof(CameraEtcCondition, onBossCamColl) == 0x10);
static_assert(offsetof(CameraEtcCondition, pad14) == 0x14);
static_assert(offsetof(CameraEtcCondition, leaveHitPos) == 0x20);
static_assert(offsetof(CameraEtcCondition, leavePosUsed) == 0x30);
static_assert(offsetof(CameraEtcCondition, leaveHoldTime) == 0x34);
static_assert(offsetof(CameraEtcCondition, pad38) == 0x38);
static_assert(sizeof(CameraEtcCondition) == 0x40);

}  // namespace gamecore
