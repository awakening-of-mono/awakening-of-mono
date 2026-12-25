#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/game_util/interp_ratio_cntrl_struct.h"

namespace gamecore {

// The 0x44-byte aim-angle rotation work CAM_doit_aim_angle_rot steps (NormalCameraModeCtrl::aimRot04/48/8C,
// ViewCutAvoidCntrl's yaw and pitch). +0x00 picks yaw (0) or pitch; clipMaxRotVel, yawShortestRotFlag and
// interpReset are what CAM_set_clip_max_rot_vel / CAM_set_yaw_shortest_rot_flag / CAM_interp_reset_aim_rot_common set.
struct AimAngleRot {
    std::int32_t pitchMode;  // guess
    std::int32_t rotating;   // guess
    std::int32_t reached;    // guess
    float clipMaxRotVel;
    std::int32_t yawShortestRotFlag;
    float pitchBoundPos;           // GAMEUTIL_inc_or_dec_for_near_to_aim_pitch boundPos // guess
    float pitchBoundNeg;           // GAMEUTIL_inc_or_dec_for_near_to_aim_pitch boundNeg // guess
    std::int32_t pitchAllowCross;  // GAMEUTIL_inc_or_dec_for_near_to_aim_pitch allowCross // guess
    std::int32_t interpReset;
    ::manager::InterpRatioCntrl interp;
};

// CameraControlBlock::viewCutAvoidCntrl: the view-cut avoid state, then a yaw and a pitch AimAngleRot, then the
// two interp start times CAM_set_param_view_cut_avoid_cntrl stores.
struct ViewCutAvoidCntrl {
    std::int32_t state;      // guess
    float holdTime;          // guess
    float elapsed;           // guess
    AimAngleRot yawRot;      // guess
    AimAngleRot pitchRot;    // guess
    float yawInterpStart;    // guess
    float pitchInterpStart;  // guess
};
static_assert(offsetof(ViewCutAvoidCntrl, state) == 0x0);
static_assert(offsetof(ViewCutAvoidCntrl, holdTime) == 0x4);
static_assert(offsetof(ViewCutAvoidCntrl, elapsed) == 0x8);
static_assert(offsetof(ViewCutAvoidCntrl, yawRot) == 0xC);
static_assert(offsetof(ViewCutAvoidCntrl, pitchRot) == 0x50);
static_assert(offsetof(ViewCutAvoidCntrl, yawInterpStart) == 0x94);
static_assert(offsetof(ViewCutAvoidCntrl, pitchInterpStart) == 0x98);
static_assert(sizeof(ViewCutAvoidCntrl) == 0x9C);
static_assert(offsetof(AimAngleRot, pitchMode) == 0x0);
static_assert(offsetof(AimAngleRot, rotating) == 0x4);
static_assert(offsetof(AimAngleRot, reached) == 0x8);
static_assert(offsetof(AimAngleRot, clipMaxRotVel) == 0xC);
static_assert(offsetof(AimAngleRot, yawShortestRotFlag) == 0x10);
static_assert(offsetof(AimAngleRot, pitchBoundPos) == 0x14);
static_assert(offsetof(AimAngleRot, pitchBoundNeg) == 0x18);
static_assert(offsetof(AimAngleRot, pitchAllowCross) == 0x1C);
static_assert(offsetof(AimAngleRot, interpReset) == 0x20);
static_assert(offsetof(AimAngleRot, interp) == 0x24);
static_assert(sizeof(AimAngleRot) == 0x44);

}  // namespace gamecore
