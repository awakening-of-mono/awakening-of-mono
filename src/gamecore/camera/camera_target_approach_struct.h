#pragma once

#include <cstddef>
#include <cstdint>
#include "../game_util/status_manager.h"

namespace gamecore {

// constructor_camera_target_approach: the status at +0, the position filter at +0x10, the aim rotation at +0x44.
// The aim rotation runs past the 0x44 bytes CameraControlBlock::targetApproach holds, so no size is claimed.
struct CameraTargetApproach {
    StatusManager status00;
    std::uint8_t filter10[0x30];
    float targetYaw;  // guess
    std::uint8_t aimRot44[0x4];
};
static_assert(offsetof(CameraTargetApproach, status00) == 0x0);
static_assert(offsetof(CameraTargetApproach, filter10) == 0x10);
static_assert(offsetof(CameraTargetApproach, targetYaw) == 0x40);
static_assert(offsetof(CameraTargetApproach, aimRot44) == 0x44);

// reset_camera_target_visible_angle_manager: twenty 0x30 entries from +0x10, then the trailer at +0x3D0.
struct CameraTargetVisibleAngle {
    std::int32_t visible;    // guess
    float yaw;               // guess
    float pitch;             // guess
    float time;              // guess
    float visibilityPos[4];  // guess
    float camPos[4];         // guess
};
static_assert(offsetof(CameraTargetVisibleAngle, visible) == 0x0);
static_assert(offsetof(CameraTargetVisibleAngle, yaw) == 0x4);
static_assert(offsetof(CameraTargetVisibleAngle, pitch) == 0x8);
static_assert(offsetof(CameraTargetVisibleAngle, time) == 0xC);
static_assert(offsetof(CameraTargetVisibleAngle, visibilityPos) == 0x10);
static_assert(offsetof(CameraTargetVisibleAngle, camPos) == 0x20);
static_assert(sizeof(CameraTargetVisibleAngle) == 0x30);

struct CameraTargetVisibleAngleManager {
    std::int32_t probeIndex;  // guess
    std::uint8_t pad04[0xC];
    CameraTargetVisibleAngle entries[20];
    std::int32_t heldAngleValid;    // guess
    float heldYaw;                  // guess
    float unused_heldPitch;         // written, never read; guess
    std::int32_t probeCount;  // guess
    float angleRange;         // guess
    float keepTime;           // guess
    float angleStep;          // guess
};
static_assert(offsetof(CameraTargetVisibleAngleManager, probeIndex) == 0x0);
static_assert(offsetof(CameraTargetVisibleAngleManager, entries) == 0x10);
static_assert(offsetof(CameraTargetVisibleAngleManager, heldAngleValid) == 0x3D0);
static_assert(offsetof(CameraTargetVisibleAngleManager, heldYaw) == 0x3D4);
static_assert(offsetof(CameraTargetVisibleAngleManager, unused_heldPitch) == 0x3D8);
static_assert(offsetof(CameraTargetVisibleAngleManager, probeCount) == 0x3DC);
static_assert(offsetof(CameraTargetVisibleAngleManager, angleRange) == 0x3E0);
static_assert(offsetof(CameraTargetVisibleAngleManager, keepTime) == 0x3E4);
static_assert(offsetof(CameraTargetVisibleAngleManager, angleStep) == 0x3E8);
static_assert(sizeof(CameraTargetVisibleAngleManager) == 0x3EC);

}  // namespace gamecore
