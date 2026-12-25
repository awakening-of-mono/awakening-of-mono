#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the pluralbone_ik_subparam_def sheet (_PluralBoneIKSubParam): nico_gazeHeadIK4's rates. The angles are
// degrees.
struct PluralBoneIKSubParam {
    float blendRate;      // guess
    float turnSpeed;      // guess
    float onTargetAngle;  // guess
    float returnSteps;    // guess
    float holdTime;       // guess
};
static_assert(offsetof(PluralBoneIKSubParam, blendRate) == 0x0);
static_assert(offsetof(PluralBoneIKSubParam, turnSpeed) == 0x4);
static_assert(offsetof(PluralBoneIKSubParam, onTargetAngle) == 0x8);
static_assert(offsetof(PluralBoneIKSubParam, returnSteps) == 0xC);
static_assert(offsetof(PluralBoneIKSubParam, holdTime) == 0x10);
static_assert(sizeof(PluralBoneIKSubParam) == 0x14);

// A row of the pluralbone_ik_param2_def sheet (_PluralBoneIKParam2): nico_gazeHeadIK4's chain depth, its angle limits
// (a GazeAddChannelDef row) and its rates. The two words at 0xC have no reader.
struct PluralBoneIKParam2 {
    ::kernel::ps2mem::BackRef<void> limitsRef;    // guess
    std::uint32_t depth;                          // guess
    ::kernel::ps2mem::BackRef<void> subParamRef;  // guess
    std::uint8_t pad0C[0x8];
};
static_assert(offsetof(PluralBoneIKParam2, limitsRef) == 0x0);
static_assert(offsetof(PluralBoneIKParam2, depth) == 0x4);
static_assert(offsetof(PluralBoneIKParam2, subParamRef) == 0x8);
static_assert(offsetof(PluralBoneIKParam2, pad0C) == 0xC);
static_assert(sizeof(PluralBoneIKParam2) == 0x14);

// A row of the gazeadd_channel_def sheet (_GazeAddChannelDef): the gaze's angle limits in degrees, X pair first
// (adjustQuaternionYXZForLimit2 takes the Y pair first). The ref at 0 has no reader here.
struct GazeAddChannelDef {
    std::uint8_t pad00[0x4];
    float limitXNeg;  // guess
    float limitXPos;  // guess
    float limitYNeg;  // guess
    float limitYPos;  // guess
};
static_assert(offsetof(GazeAddChannelDef, pad00) == 0x0);
static_assert(offsetof(GazeAddChannelDef, limitXNeg) == 0x4);
static_assert(offsetof(GazeAddChannelDef, limitXPos) == 0x8);
static_assert(offsetof(GazeAddChannelDef, limitYNeg) == 0xC);
static_assert(offsetof(GazeAddChannelDef, limitYPos) == 0x10);
static_assert(sizeof(GazeAddChannelDef) == 0x14);

}  // namespace gamecore
