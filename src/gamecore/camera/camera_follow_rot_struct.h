#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/game_util/double_spring_interp_cntrl_struct.h"

namespace gamecore {

// One ratio control and the value control it drives (updateParametersByObjectType, six in a row).
struct CameraFollowRotMotionFilter {
    std::uint8_t ratio[0x20];  // guess
    std::uint8_t value[0xC];   // guess
};
static_assert(offsetof(CameraFollowRotMotionFilter, ratio) == 0x00);
static_assert(offsetof(CameraFollowRotMotionFilter, value) == 0x20);
static_assert(sizeof(CameraFollowRotMotionFilter) == 0x2C);

// CameraControlBlock::followRot, the work CAM_doit_follow_rot drives.
struct CameraFollowRot {
    std::uint8_t visibleRatio[0x20];  // guess
    std::uint8_t modeRatio[0x20];
    std::uint8_t motionKindRatio[0x20];           // guess
    CameraFollowRotMotionFilter motionFilter[6];  // guess
    std::uint8_t pad168[0x8];
    float lookAtPos[4];    // guess
    float yawAimPos[4];    // guess
    float pitchAimPos[4];  // guess
    float visibleWeight;   // guess
    float modeWeight;      // guess
    float motionKindWeight;  // guess
    float lookAtDistWeight;  // guess
    float targetAngle;       // guess
    float targetAngleRatio;  // guess
    float yawOffset;         // guess
    std::uint8_t pad1BC[0x4];
    ::manager::DoubleSpringInterpCntrl3D targetSpring;  // guess
    float springGoal[4];                                // guess
};
static_assert(offsetof(CameraFollowRot, visibleRatio) == 0x00);
static_assert(offsetof(CameraFollowRot, modeRatio) == 0x20);
static_assert(offsetof(CameraFollowRot, motionKindRatio) == 0x40);
static_assert(offsetof(CameraFollowRot, motionFilter) == 0x60);
static_assert(offsetof(CameraFollowRot, pad168) == 0x168);
static_assert(offsetof(CameraFollowRot, lookAtPos) == 0x170);
static_assert(offsetof(CameraFollowRot, yawAimPos) == 0x180);
static_assert(offsetof(CameraFollowRot, pitchAimPos) == 0x190);
static_assert(offsetof(CameraFollowRot, visibleWeight) == 0x1A0);
static_assert(offsetof(CameraFollowRot, modeWeight) == 0x1A4);
static_assert(offsetof(CameraFollowRot, motionKindWeight) == 0x1A8);
static_assert(offsetof(CameraFollowRot, lookAtDistWeight) == 0x1AC);
static_assert(offsetof(CameraFollowRot, targetAngle) == 0x1B0);
static_assert(offsetof(CameraFollowRot, targetAngleRatio) == 0x1B4);
static_assert(offsetof(CameraFollowRot, yawOffset) == 0x1B8);
static_assert(offsetof(CameraFollowRot, targetSpring) == 0x1C0);
static_assert(offsetof(CameraFollowRot, springGoal) == 0x200);
static_assert(sizeof(CameraFollowRot) == 0x210);

}  // namespace gamecore
