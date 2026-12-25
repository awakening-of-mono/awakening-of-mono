#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/game_util/double_spring_interp_cntrl_struct.h"

namespace gamecore {

// CAM_reset_slope_cntrl constructs two, at +0x40 and +0xC0 of the slope control, so the stride is 0x80.
// The 8-byte +0x10 (ld/sd) gives it alignment 8; 0x80 and every placement are multiples of 8.
struct ColPlaneInfoFilter {
    std::int32_t unused_00;  // written, never read
    std::int32_t unused_04;  // written, never read
    std::int32_t exist;  // guess
    std::uint8_t padC[0x4];
    std::uint64_t colAttr;  // guess
    std::uint8_t pad18[0x8];
    float plane[4];
    float position[4];
    float objPos[4];  // guess
    std::int32_t geometryP;
    std::uint8_t pad54[0xC];
    std::int32_t updated;     // guess
    float distanceSq;         // guess
    std::int32_t keepMotion;  // guess
    float nonexistenceTime;
    float updateDistance;
    float eraseTime;
    std::uint8_t pad78[0x8];
};
static_assert(offsetof(ColPlaneInfoFilter, unused_00) == 0x0);
static_assert(offsetof(ColPlaneInfoFilter, unused_04) == 0x4);
static_assert(offsetof(ColPlaneInfoFilter, exist) == 0x8);
static_assert(offsetof(ColPlaneInfoFilter, colAttr) == 0x10);
static_assert(offsetof(ColPlaneInfoFilter, plane) == 0x20);
static_assert(offsetof(ColPlaneInfoFilter, position) == 0x30);
static_assert(offsetof(ColPlaneInfoFilter, objPos) == 0x40);
static_assert(offsetof(ColPlaneInfoFilter, geometryP) == 0x50);
static_assert(offsetof(ColPlaneInfoFilter, updated) == 0x60);
static_assert(offsetof(ColPlaneInfoFilter, distanceSq) == 0x64);
static_assert(offsetof(ColPlaneInfoFilter, keepMotion) == 0x68);
static_assert(offsetof(ColPlaneInfoFilter, nonexistenceTime) == 0x6C);
static_assert(offsetof(ColPlaneInfoFilter, updateDistance) == 0x70);
static_assert(offsetof(ColPlaneInfoFilter, eraseTime) == 0x74);
static_assert(sizeof(ColPlaneInfoFilter) == 0x80);

// CAM_reset_slope_cntrl constructs it at +0x90 of the default angle; constructor_camera_default_angle's next member is +0x350.
struct CameraSlopeCntrl {
    ::manager::DoubleSpringInterpCntrl spring;
    float groundSlopeAngle;  // guess
    float slopePitch;        // guess
    float directionWeight;   // guess
    float riseAngle;         // guess
    float risePitch;         // guess
    float riseRatio;         // guess
    float pitchAngle;        // guess
    std::uint8_t pad3C[0x4];
    ColPlaneInfoFilter filter40;
    ColPlaneInfoFilter filterC0;
    std::int32_t state;       // guess
    std::int32_t sweepCount;  // guess
    float latchedYaw;         // guess
    std::int32_t resultHeld;  // guess
    float holdTimer;          // guess
    std::uint8_t pad154[0xC];
    float heldPos[4];  // guess
    float heldRatio;   // guess
    float heldAngle;   // guess
    std::uint8_t pad178[0x8];
    float sweepStart[4];   // guess
    float sweepEnd[4];     // guess
    float basePos[4];      // guess
    float maxAnglePos[4];  // guess
    float maxAngle;        // guess
    std::uint8_t pad1C4[0xC];
    float targetPos[4];        // guess
    float reachRatio;          // guess
    float targetAngle;         // guess
    float riseAngleThreshold;  // guess
    float riseAngleScale;      // guess
    float riseSnapStep;        // guess
    float reach;               // guess
    float nearDistance;        // guess
    std::int32_t sweepSteps;   // guess
    float sweepPoint[4];       // guess
    float sweepProbe[4];       // guess
    std::int32_t sweepHit;     // guess
    std::uint8_t pad224[0xC];
    float sweepHitPos[4];           // guess
    float targetProbeFrom[4];       // guess
    float targetProbeTo[4];         // guess
    std::int32_t targetProbeValid;  // guess
    std::uint8_t pad264[0xC];
    float targetProbePos[4];   // guess
    float approachFrom[4];     // guess
    float approachTo[4];       // guess
    std::int32_t approachHit;  // guess
    std::uint8_t pad2A4[0xC];
    float approachHitPos[4];  // guess
};
static_assert(offsetof(CameraSlopeCntrl, spring) == 0x0);
static_assert(offsetof(CameraSlopeCntrl, groundSlopeAngle) == 0x20);
static_assert(offsetof(CameraSlopeCntrl, slopePitch) == 0x24);
static_assert(offsetof(CameraSlopeCntrl, directionWeight) == 0x28);
static_assert(offsetof(CameraSlopeCntrl, riseAngle) == 0x2C);
static_assert(offsetof(CameraSlopeCntrl, risePitch) == 0x30);
static_assert(offsetof(CameraSlopeCntrl, riseRatio) == 0x34);
static_assert(offsetof(CameraSlopeCntrl, pitchAngle) == 0x38);
static_assert(offsetof(CameraSlopeCntrl, filter40) == 0x40);
static_assert(offsetof(CameraSlopeCntrl, filterC0) == 0xC0);
static_assert(offsetof(CameraSlopeCntrl, state) == 0x140);
static_assert(offsetof(CameraSlopeCntrl, sweepCount) == 0x144);
static_assert(offsetof(CameraSlopeCntrl, latchedYaw) == 0x148);
static_assert(offsetof(CameraSlopeCntrl, resultHeld) == 0x14C);
static_assert(offsetof(CameraSlopeCntrl, holdTimer) == 0x150);
static_assert(offsetof(CameraSlopeCntrl, heldPos) == 0x160);
static_assert(offsetof(CameraSlopeCntrl, heldRatio) == 0x170);
static_assert(offsetof(CameraSlopeCntrl, heldAngle) == 0x174);
static_assert(offsetof(CameraSlopeCntrl, sweepStart) == 0x180);
static_assert(offsetof(CameraSlopeCntrl, sweepEnd) == 0x190);
static_assert(offsetof(CameraSlopeCntrl, basePos) == 0x1A0);
static_assert(offsetof(CameraSlopeCntrl, maxAnglePos) == 0x1B0);
static_assert(offsetof(CameraSlopeCntrl, maxAngle) == 0x1C0);
static_assert(offsetof(CameraSlopeCntrl, targetPos) == 0x1D0);
static_assert(offsetof(CameraSlopeCntrl, reachRatio) == 0x1E0);
static_assert(offsetof(CameraSlopeCntrl, targetAngle) == 0x1E4);
static_assert(offsetof(CameraSlopeCntrl, riseAngleThreshold) == 0x1E8);
static_assert(offsetof(CameraSlopeCntrl, riseAngleScale) == 0x1EC);
static_assert(offsetof(CameraSlopeCntrl, riseSnapStep) == 0x1F0);
static_assert(offsetof(CameraSlopeCntrl, reach) == 0x1F4);
static_assert(offsetof(CameraSlopeCntrl, nearDistance) == 0x1F8);
static_assert(offsetof(CameraSlopeCntrl, sweepSteps) == 0x1FC);
static_assert(offsetof(CameraSlopeCntrl, sweepPoint) == 0x200);
static_assert(offsetof(CameraSlopeCntrl, sweepProbe) == 0x210);
static_assert(offsetof(CameraSlopeCntrl, sweepHit) == 0x220);
static_assert(offsetof(CameraSlopeCntrl, sweepHitPos) == 0x230);
static_assert(offsetof(CameraSlopeCntrl, targetProbeFrom) == 0x240);
static_assert(offsetof(CameraSlopeCntrl, targetProbeTo) == 0x250);
static_assert(offsetof(CameraSlopeCntrl, targetProbeValid) == 0x260);
static_assert(offsetof(CameraSlopeCntrl, targetProbePos) == 0x270);
static_assert(offsetof(CameraSlopeCntrl, approachFrom) == 0x280);
static_assert(offsetof(CameraSlopeCntrl, approachTo) == 0x290);
static_assert(offsetof(CameraSlopeCntrl, approachHit) == 0x2A0);
static_assert(offsetof(CameraSlopeCntrl, approachHitPos) == 0x2B0);
static_assert(sizeof(CameraSlopeCntrl) == 0x2C0);

}  // namespace gamecore
