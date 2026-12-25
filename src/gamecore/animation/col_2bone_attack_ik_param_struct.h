#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// NICO type _Col2BoneAttackIKParam (col_2bone_attack_ik_param_def, 0x18, ref +0x0): what MotIkCtrlWork::
// typeParameterRef resolves to for the PINATTACKIK foot calc (spatialTargetTransform,
// nico_IK_footPosCalc_AimPositionXZ).
struct Col2BoneAttackIKParam {
    std::uint32_t colliderRef;  // packed sheet reference; the entityPerFrameUpdate collider  // guess
    float maxStepLen;           // the XZ step clamp  // guess
    float targetOffset[3];      // guess
    float blendTime;            // copied to PinAttackIkWorkNode blendTime / blendTimer  // guess
};
static_assert(offsetof(Col2BoneAttackIKParam, colliderRef) == 0x0);
static_assert(offsetof(Col2BoneAttackIKParam, maxStepLen) == 0x4);
static_assert(offsetof(Col2BoneAttackIKParam, targetOffset) == 0x8);
static_assert(offsetof(Col2BoneAttackIKParam, blendTime) == 0x14);
static_assert(sizeof(Col2BoneAttackIKParam) == 0x18);

}  // namespace gamecore
