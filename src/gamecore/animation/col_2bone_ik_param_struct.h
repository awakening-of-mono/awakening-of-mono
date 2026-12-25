#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the col_2bone_ik_param_def sheet (_Col2BoneIKParam, 0x5C; refs 0x3C, 0x40): the leg block
// entityPerFrameUpdate reads (its `collider`) through the MotIkCtrlWork type-parameter ref, and
// computeCompositeTransform takes as t0 for the settle offset. Retail sheet type 37 by name; every leg-IK
// _MotIKCtrlDef parameter ref (23 characters) targets row 0 of a type-37 def.
struct Col2BoneIKParam {
    std::uint32_t
        flags;  // bits 0x10000/0x20000/0x40000/0x80000 (entityPerFrameUpdate); low halfword: a characterTypeGroups index // guess
    float refineDirOffset;  // refineLegRayByRotation scaleOut // guess
    std::uint32_t
        searchMode;    // character_ikcolsearch mode (0 ray, 1 arc); non-zero cancels the suspension drop // guess
    float searchUp;    // guess
    float searchDown;  // negated as character_ikcolsearch rangeEnd // guess
    float groundRotBlendTime;                   // guess
    float hitHeightBlendTime;                   // guess
    float settleTime;                           // guess
    float settleRateDist;                       // guess
    float unused_24;                            // sheet data, never read
    float angleLimitDeg;                        // guess
    float unused_2C;                            // sheet data, never read
    float wobbleTime;                           // guess
    float wobbleAmp;                            // guess
    float wobbleFreq;                           // guess
    ::kernel::ps2mem::BackRef<void> motionRef;  // GetAnimObjResource's argument  // guess
    ::kernel::ps2mem::BackRef<void>
        effectRef;  // ExecEff's argument; entityPerFrameUpdate calls computeCompositeTransform only when it resolves  // guess
    float settleOffsetX;  // guess
    float settleOffsetY;  // guess
    float settleOffsetZ;  // guess
    float settleRotYDeg;  // guess
    float settleRotXDeg;  // guess
    float settleRotZDeg;  // guess
};
static_assert(offsetof(Col2BoneIKParam, flags) == 0x0);
static_assert(offsetof(Col2BoneIKParam, refineDirOffset) == 0x4);
static_assert(offsetof(Col2BoneIKParam, searchMode) == 0x8);
static_assert(offsetof(Col2BoneIKParam, searchUp) == 0xC);
static_assert(offsetof(Col2BoneIKParam, wobbleFreq) == 0x38);
static_assert(offsetof(Col2BoneIKParam, motionRef) == 0x3C);
static_assert(offsetof(Col2BoneIKParam, effectRef) == 0x40);
static_assert(offsetof(Col2BoneIKParam, settleOffsetX) == 0x44);
static_assert(offsetof(Col2BoneIKParam, settleOffsetY) == 0x48);
static_assert(offsetof(Col2BoneIKParam, settleOffsetZ) == 0x4C);
static_assert(offsetof(Col2BoneIKParam, settleRotYDeg) == 0x50);
static_assert(offsetof(Col2BoneIKParam, settleRotXDeg) == 0x54);
static_assert(offsetof(Col2BoneIKParam, settleRotZDeg) == 0x58);
static_assert(sizeof(Col2BoneIKParam) == 0x5C);
// Col2BoneIKParam::flags bits as entityPerFrameUpdate reads them: 0x10000 searches the characterTypeGroups entry the
// low halfword picks instead of the character's collision finder; 0x20000 rotates from the option node's base
// quaternion and extends the target along its Y axis; 0x80000 keeps the per-leg IK block and blends it.
inline constexpr std::uint32_t kCol2BoneIkTypeGroupSearch = 0x10000u;  // guess
inline constexpr std::uint32_t kCol2BoneIkBaseQuat = 0x20000u;         // guess
inline constexpr std::uint32_t kCol2BoneIkLegBlock = 0x80000u;         // guess

}  // namespace gamecore
