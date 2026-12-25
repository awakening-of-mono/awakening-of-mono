#pragma once

#include <cstdint>
#include "../effects/discharge_work_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

// Exact port of CheckDeathTentacle (PREVIEW GAMECORE 0x40144AC0).
// UPGRADED: mods -- CheckDeathTentacle is hookable
inline int32_t CheckDeathTentacle() {
    AOM_MOD_HOOK(CheckDeathTentacle);
    // sect 5 base 0x40208DF0 + addend 0x101C.
    int32_t* flag = reinterpret_cast<int32_t*>(&deathTentaclePending());
    if (*flag != 0) {  // 40144ac8/acc
        *flag = 0;     // 40144ad4
        return 0;      // 40144adc
    }
    return 1;  // 40144ae4
}

// Exact port of NICO_is_quake_attack_hit (PREVIEW GAMECORE 0x4013E5E0):
// UPGRADED: mods -- NICO_is_quake_attack_hit is hookable
inline bool NICO_is_quake_attack_hit(void* collisionObj) {
    AOM_MOD_HOOK(NICO_is_quake_attack_hit, collisionObj);
    uint64_t parentAttr[2];
    parentAttr[0] = 0;
    std::int32_t hasParent = ::manager::GAMEUTIL_get_parent_collision_attribute(
        parentAttr, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(collisionObj)));
    return hasParent == 1;
}

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);

// Exact port of NICO_is_hit_except_underwater (RETAIL GAMECORE 0x40144168)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013E6A0 -- character class offsets
// UPGRADED: mods -- NICO_is_hit_except_underwater is hookable

inline uint32_t NICO_is_hit_except_underwater(void* charaObj) {
    AOM_MOD_HOOK(NICO_is_hit_except_underwater, charaObj);
    // a0 is charaObj: 0x4013e6ac `jal GAMEUTIL_is_player_obj` has delay slot
    // 0x4013e6b0 `daddu s0,a0,zero`, which SAVES a0 (it does not clobber it), and the same value
    // is handed to GetCharacterClass at 0x4013e6bc `daddu a0,s0,zero`.
    bool isPlayer = GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(charaObj)));
    if (isPlayer) {
        ::manager::CharacterClass* charaClass =
            ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 4013e6c0
        int32_t motionState = static_cast<int32_t>(charaClass->controlMode);
        if (motionState == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                               "ControlMode_PLAYER_SWIM_DASH"))) {  // 0x4013E6D4 beq a1,a0
            return 0;                                               // in the swim-dash control mode -- not hit
        }
    }
    return 1;  // is hit
}

// Exact port of setDischargeParam (PREVIEW GAMECORE 0x40145258):
// UPGRADED: mods -- setDischargeParam is hookable
inline void setDischargeParam(float range, float intensity, int objHandle, uint32_t* posVec4) {
    AOM_MOD_HOOK(setDischargeParam, range, intensity, objHandle, posVec4);
    float* effectWork = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getSpecialEffectObjWork(objHandle)));
    effectWork[1] = intensity;
    effectWork[0] = range;
    uint32_t posY = posVec4[1];
    uint32_t posZ = posVec4[2];
    uint32_t posW = posVec4[3];
    uint32_t* const pos = reinterpret_cast<uint32_t*>(
        ::kernel::ps2mem::ps2ptr<SpecialEffectObj>(static_cast<std::uint32_t>(objHandle))->pos);
    pos[0] = posVec4[0];
    pos[1] = posY;
    pos[2] = posZ;
    pos[3] = posW;
}

}  // namespace gamecore

#include "boss_common.h"
// === end transitional wrapper ===
