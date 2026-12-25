#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "script_tasks_boss_decls.h"

namespace gamecore {
// Exact port of nico_IK_recomputeAll (PREVIEW GAMECORE 0x401365B0):
// UPGRADED: mods -- nico_IK_recomputeAll is hookable
inline void nico_IK_recomputeAll(int* ikReq) {
    AOM_MOD_HOOK(nico_IK_recomputeAll, ikReq);
    int32_t scale = ikReq[0xb8 / 4];
    int32_t outMatrices = ikReq[2];
    int32_t outQuats = ikReq[3];
    int32_t skeleton = ikReq[4];
    int32_t localQuats = ikReq[1];
    int32_t rootTrans = ikReq[0xb4 / 4];
    ::manager::GetMotionMatrix(
        outMatrices, outQuats, skeleton, localQuats,
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rootTrans)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scale)));  // 401365d8 j (tail call)
}

// Exact port of nico_IK_TargetFromRoot (PREVIEW GAMECORE 0x40136600):
// UPGRADED: mods -- nico_IK_TargetFromRoot is hookable
inline void nico_IK_TargetFromRoot(int* ikReq) {
    AOM_MOD_HOOK(nico_IK_TargetFromRoot, ikReq);
    uint32_t targetNode = static_cast<uint32_t>(ikReq[5]);
    uint32_t outMatrices = static_cast<uint32_t>(ikReq[2]);
    uint32_t outQuats = static_cast<uint32_t>(ikReq[3]);
    int32_t skeleton = ikReq[4];
    uint32_t localQuats = static_cast<uint32_t>(ikReq[1]);
    uint32_t rootTrans = static_cast<uint32_t>(ikReq[0xb4 / 4]);
    uint32_t scale = static_cast<uint32_t>(ikReq[0xb8 / 4]);
    ::manager::GetMotionMatrixOfTargetFromRoot(                   // 4013662c j (tail call)
        ::kernel::ps2mem::ps2ptr<float>(outMatrices), ::kernel::ps2mem::ps2ptr<float>(outQuats), skeleton,
        ::kernel::ps2mem::ps2ptr<float>(localQuats), ::kernel::ps2mem::ps2ptr<float>(rootTrans),
        ::kernel::ps2mem::ps2ptr<float>(scale), targetNode);
}
}  // namespace gamecore
