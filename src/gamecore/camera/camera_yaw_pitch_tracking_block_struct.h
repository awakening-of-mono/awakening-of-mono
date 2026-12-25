#pragma once

#include <cstddef>
#include <cstdint>

// The by-pointer block built on the stack by the four yaw/pitch update routines and read by
// updateCameraYawPitchTracking. Written whole at sp+0..sp+0x88; +0x84/+0x88 are read back. No sizeof
// assert: the binary shows the last member only, the frame's next used slot is further away.
namespace gamecore {

struct CameraYawPitchTrackingBlock {  // guess
    float direction[4];               // guess
    float yaw;                        // guess
    float pitch;                      // guess
    std::int32_t yawStartFlag;        // guess
    std::int32_t pitchStartFlag;      // guess
    float regionHoldTime;             // guess
    float yawOuterWidth;              // guess
    float yawInnerWidth;              // guess
    float yawRegionWidth;             // guess
    float yawRateFar0;                // guess
    float yawRateNear0;               // guess
    float yawBlendRange0;             // guess
    float yawBlendExp0;               // guess
    float yawRateFar1;                // guess
    float yawRateNear1;               // guess
    float yawBlendRange1;             // guess
    float yawBlendExp1;               // guess
    float pitchOuterWidth;            // guess
    float pitchInnerWidth;            // guess
    float pitchRegionSize;            // guess
    float pitchRateFar0;              // guess
    float pitchRateNear0;             // guess
    float pitchBlendRange0;           // guess
    float pitchBlendExp0;             // guess
    float pitchRateFar1;              // guess
    float pitchRateNear1;             // guess
    float pitchBlendRange1;           // guess
    float pitchBlendExp1;             // guess
    float warpDistThresh;             // guess
    float warpAngleThresh;            // guess
    std::int32_t yawMoving;           // guess
    std::int32_t pitchMoving;         // guess
};
static_assert(offsetof(CameraYawPitchTrackingBlock, direction) == 0x0);
static_assert(offsetof(CameraYawPitchTrackingBlock, yaw) == 0x10);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitch) == 0x14);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawStartFlag) == 0x18);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchStartFlag) == 0x1C);
static_assert(offsetof(CameraYawPitchTrackingBlock, regionHoldTime) == 0x20);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawOuterWidth) == 0x24);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawInnerWidth) == 0x28);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawRegionWidth) == 0x2C);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawRateFar0) == 0x30);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawRateNear0) == 0x34);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawBlendRange0) == 0x38);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawBlendExp0) == 0x3C);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawRateFar1) == 0x40);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawRateNear1) == 0x44);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawBlendRange1) == 0x48);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawBlendExp1) == 0x4C);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchOuterWidth) == 0x50);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchInnerWidth) == 0x54);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchRegionSize) == 0x58);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchRateFar0) == 0x5C);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchRateNear0) == 0x60);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchBlendRange0) == 0x64);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchBlendExp0) == 0x68);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchRateFar1) == 0x6C);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchRateNear1) == 0x70);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchBlendRange1) == 0x74);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchBlendExp1) == 0x78);
static_assert(offsetof(CameraYawPitchTrackingBlock, warpDistThresh) == 0x7C);
static_assert(offsetof(CameraYawPitchTrackingBlock, warpAngleThresh) == 0x80);
static_assert(offsetof(CameraYawPitchTrackingBlock, yawMoving) == 0x84);
static_assert(offsetof(CameraYawPitchTrackingBlock, pitchMoving) == 0x88);

}  // namespace gamecore
