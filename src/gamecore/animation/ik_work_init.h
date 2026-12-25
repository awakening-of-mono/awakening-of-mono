#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../boss/worm/tail_ik_work_struct.h"

namespace manager {
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}  // namespace manager

namespace gamecore {

// Exact port of initAimIKWork (RETAIL GAMECORE 0x402244F8)
// UPGRADED: mods -- initAimIKWork is hookable
inline void initAimIKWork(uint64_t charaObj, uint64_t initParam, uint8_t* ikWork) {
    AOM_MOD_HOOK(initAimIKWork, charaObj, initParam, ikWork);
    uint32_t* work = reinterpret_cast<uint32_t*>(ikWork);
    work[0] = 0;
    work[1] = 0;
    work[2] = 0;
    work[3] = 0x3f800000;
    work[4] = 0;
    work[5] = 0;
    work[6] = 0;
    work[7] = 0x3f800000;
    work[8] = 0;
    work[10] = 0x3f800000;
    work[9] = 0;
}

// Exact port of updateAttackWaistIKWork (RETAIL GAMECORE 0x40224E00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40202038 -- character class offsets
// UPGRADED: mods -- updateAttackWaistIKWork is hookable
inline void updateAttackWaistIKWork(void* charaObj, uint8_t* ikSource) {
    AOM_MOD_HOOK(updateAttackWaistIKWork, charaObj, ikSource);
    using namespace vu0;

    ::manager::CharacterClass* v0_skeleton =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 40202044

    uint8_t* v1_dest = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v0_skeleton->workModules[1]));

    // Load 16 bytes from source and store to destination
    vec4f v0_data = load(ikSource);
    store(v1_dest, v0_data);
}

// Exact port of initAttackWaistIKWork (RETAIL GAMECORE 0x40224E38)
// UPGRADED: mods -- initAttackWaistIKWork is hookable
inline void initAttackWaistIKWork(uint64_t charaObj, uint64_t initParam, uint8_t* ikWork) {
    AOM_MOD_HOOK(initAttackWaistIKWork, charaObj, initParam, ikWork);
    uint32_t* work = reinterpret_cast<uint32_t*>(ikWork);
    work[0] = 0;
    work[1] = 0;
    work[2] = 0;
    work[3] = 0x3f800000;
    work[4] = 0;
    work[5] = 0;
    work[6] = 0;
    work[7] = 0x3f800000;
    work[8] = 0;
    work[10] = 0x3f800000;
    work[9] = 0;
}

// Exact port of nico_attackIK_optBone (RETAIL GAMECORE 0x40224E60)
// UPGRADED: mods -- nico_attackIK_optBone is hookable
inline void nico_attackIK_optBone(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_attackIK_optBone, ikParam);
    // Stack frame: 32 bytes
    uint8_t sp[16];  // sp+0

    uint32_t a3_bone_idx = static_cast<uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->nodeIndex);
    // 0x402020bc `lw a2,0(v0)` (jal delay slot) -- 4-byte field; was an 8-byte host read (void**).
    void* a2_char = reinterpret_cast<void*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->characterObj));

    // Call bone calculator
    ::manager::GetMotionNodeQuaternionPos(
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(
            cell::gamecore::attackIkRefQuat)) /* .bss+0x22010 (retail bss at 0x40233F80), 40224e6c/70 */,
        reinterpret_cast<float*>(sp), reinterpret_cast<uint8_t*>(a2_char), static_cast<int32_t>(a3_bone_idx), 0);
}

// Exact port of initTailIKWork (RETAIL GAMECORE 0x40229020)
// UPGRADED: mods -- initTailIKWork is hookable
inline void initTailIKWork(uint64_t charaObj, uint64_t initParam, int32_t ikWork) {
    AOM_MOD_HOOK(initTailIKWork, charaObj, initParam, ikWork);
    TailIKWork* const work = ::kernel::ps2mem::ps2ptr<TailIKWork>(static_cast<std::uint32_t>(ikWork));
    work->blending = 0;
    work->chainStarted = 0;
    work->blend = 0.0f;
}

}  // namespace gamecore
