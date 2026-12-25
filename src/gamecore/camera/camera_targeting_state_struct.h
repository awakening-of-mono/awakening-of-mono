#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The 0x40-byte stack record initCameraTargetingState fills for the target-offset update: the mode's
// target-offset spring parameters, the vs-offset angle parameters and the interest target it picked.
struct CameraTargetingState {     // guess
    float springK1;               // SCameraModeCommonParam::targetOfstSpringK1  // guess
    float springK2;               // guess
    float maxSpeed1;              // guess
    float sideSpringScale;        // guess
    std::uint32_t unused_10;      // only zeroed
    float farDist;                // modeLocalParam[7]; GAMEUTIL_get_dist_ratio's far bound  // guess
    std::int32_t offsetType;      // 1/2 vs-offset (2: inside a vs-offset control), 3 boss, 4 object  // guess
    float vsOfstMinAngleDeg;      // guess
    float vsOfstBlendStartDeg;    // guess
    float vsOfstBlendRangeDeg;    // guess
    float vsOfstNearRatio;        // guess
    std::int32_t targetAcquired;  // guess
    float interestPos[4];         // guess
};
static_assert(offsetof(CameraTargetingState, springK1) == 0x0);
static_assert(offsetof(CameraTargetingState, springK2) == 0x4);
static_assert(offsetof(CameraTargetingState, maxSpeed1) == 0x8);
static_assert(offsetof(CameraTargetingState, sideSpringScale) == 0xC);
static_assert(offsetof(CameraTargetingState, unused_10) == 0x10);
static_assert(offsetof(CameraTargetingState, farDist) == 0x14);
static_assert(offsetof(CameraTargetingState, offsetType) == 0x18);
static_assert(offsetof(CameraTargetingState, vsOfstMinAngleDeg) == 0x1C);
static_assert(offsetof(CameraTargetingState, vsOfstBlendStartDeg) == 0x20);
static_assert(offsetof(CameraTargetingState, vsOfstBlendRangeDeg) == 0x24);
static_assert(offsetof(CameraTargetingState, vsOfstNearRatio) == 0x28);
static_assert(offsetof(CameraTargetingState, targetAcquired) == 0x2C);
static_assert(offsetof(CameraTargetingState, interestPos) == 0x30);
static_assert(sizeof(CameraTargetingState) == 0x40);

// CameraTargetingState::offsetType, as the follow camera's target-offset setup writes it.
enum CameraTargetOffsetType : std::int32_t {
    kCameraTargetOffsetNone = 0,
    kCameraTargetOffsetVs = 1,
    kCameraTargetOffsetVsLocal = 2,  // the nearest vs-offset control matched the local one
    kCameraTargetOffsetBoss = 3,
    kCameraTargetOffsetObject = 4,
};

}  // namespace gamecore
