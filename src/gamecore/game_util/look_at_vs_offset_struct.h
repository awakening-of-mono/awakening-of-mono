#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/game_util/interp_ratio_cntrl_struct.h"

namespace gamecore {

// The work behind the GAMEUTIL_*_look_at_vs_offset functions (CameraTargetOffset + 0xD0). The three angles
// GAMEUTIL_set_parameter_look_at_vs_offset takes in degrees are kept in radians.
struct LookAtVsOffset {
    float angle;                // the value GAMEUTIL_doit_look_at_vs_offset_vec returns  // guess
    float aimLength;            // length of the first vector before it is normalized  // guess
    float lookAngle;            // the angle between the two vectors  // guess
    float dirRatio;             // 1 - the aim/view angle, interpolated to 1; scales the returned angle  // guess
    std::int32_t signChanged;   // guess
    std::int32_t sideChangeOn;  // guess
    std::int32_t needDirRatioFlag;
    ::manager::InterpRatioCntrl ratioCntrl;
    float sideChangeKeepAngle;  // guess
    float nearAngle;            // guess
    float angleRange;           // guess
    float nearValue;            // guess
    float farValue;             // guess
    float enableSideChangeAngle;
};
static_assert(offsetof(LookAtVsOffset, angle) == 0x00);
static_assert(offsetof(LookAtVsOffset, aimLength) == 0x04);
static_assert(offsetof(LookAtVsOffset, lookAngle) == 0x08);
static_assert(offsetof(LookAtVsOffset, dirRatio) == 0x0C);
static_assert(offsetof(LookAtVsOffset, signChanged) == 0x10);
static_assert(offsetof(LookAtVsOffset, sideChangeOn) == 0x14);
static_assert(offsetof(LookAtVsOffset, needDirRatioFlag) == 0x18);
static_assert(offsetof(LookAtVsOffset, ratioCntrl) == 0x1C);
static_assert(offsetof(LookAtVsOffset, sideChangeKeepAngle) == 0x3C);
static_assert(offsetof(LookAtVsOffset, nearAngle) == 0x40);
static_assert(offsetof(LookAtVsOffset, angleRange) == 0x44);
static_assert(offsetof(LookAtVsOffset, nearValue) == 0x48);
static_assert(offsetof(LookAtVsOffset, farValue) == 0x4C);
static_assert(offsetof(LookAtVsOffset, enableSideChangeAngle) == 0x50);
static_assert(sizeof(LookAtVsOffset) == 0x54);

}  // namespace gamecore
