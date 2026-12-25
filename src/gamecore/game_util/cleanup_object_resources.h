#pragma once

#include <cstdint>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // was ../../ -> resolves above src/, which does not exist  // canonical unresolved helper decls
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../nico/sight_on_work_struct.h"
#include "../nico/yaw_pitch_cntrl.h"

// Unknown GAMECORE functions in 0x4016exxx range

// Callees resolved from the GAMECORE.XFF relocation/symbol table (authoritative):
namespace gamecore {
namespace weaponfx_re {
inline std::int32_t SCRSetupWeaponPlayer(std::int32_t playerObj, std::uint32_t weaponId);  // GAMECORE 0x401b4390
}
}
extern "C" std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);  // GAMECORE 0x40164C70

// Exact port of cleanupObjectResources (RETAIL GAMECORE 0x40177210)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016EF28 -- character class +0x111C and work +0x190 (the layout maps already gave both)
// UPGRADED: mods -- cleanupObjectResources is hookable
inline void cleanupObjectResources(void* ctx) {
    AOM_MOD_HOOK(cleanupObjectResources, ctx);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));

    int32_t resA = static_cast<int32_t>(aiWork->lwsHandle2);
    if (resA != 0) {
        if (aiWork->lwsHold2 != 0) {
            ::kernel::isysRequestDeleteObj(resA);
        } else if (aiWork->lwsEnd2 == 0) {
            ::kernel::isysRequestDeleteObj(resA);
        }
        aiWork->lwsHandle2 = 0;
        aiWork->lwsEnd2 = 1;
        aiWork->lwsHold2 = 0;
    }

    int32_t resB = static_cast<int32_t>(aiWork->lwsHandle);
    if (resB != 0) {
        if (aiWork->lwsHold != 0) {
            ::kernel::isysRequestDeleteObj(resB);
        } else if (aiWork->lwsEnd == 0) {
            ::kernel::isysRequestDeleteObj(resB);
        }
        aiWork->lwsHandle = 0;
        aiWork->lwsEnd = 1;
        aiWork->lwsHold = 0;
    }

    // --- Rebind the player weapon script unless it is "none" or already bound ---
    ::manager::CharacterClass* charClassRef = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(ctx));
    ::manager::CharacterClass* charClass = charClassRef;
    // 4016eff0/eff8: `lui v1,0` + `lw v0,0(v1)` on runtime-linked import ScrParam_player_weapon_none.
    const int32_t weaponNone = static_cast<int32_t>(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrParam_player_weapon_none")));
    if (charClass->scriptSwitches[0] != weaponNone) {
        if (aiWork->weaponObj.addr == 0) {
            uint32_t weaponId = static_cast<uint32_t>(aiWork->weaponType);
            std::int32_t handle = ::gamecore::weaponfx_re::SCRSetupWeaponPlayer(
                static_cast<std::int32_t>(reinterpret_cast<intptr_t>(ctx)), weaponId);
            aiWork->weaponObj.addr = static_cast<std::uint32_t>(handle);
        }
    }

    // --- End sight-on (lock-on) targeting if active ---
    const std::uint32_t sightWork = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(&aiWork->sightOn190));
    if (is_doing_nico_sight_on(sightWork) == 1) {
        ::gamecore::end_nico_sight_on(static_cast<int>(sightWork));
    }
}

// Exact port of is_enable_reach_src_yaw_nico_sight_on (RETAIL GAMECORE 0x4016E3D8)
// UPGRADED: mods -- is_enable_reach_src_yaw_nico_sight_on is hookable
// Camera yaw enable check with angle calculations.
// Retail version: completely rewritten with simplified geometry calculations.
inline bool is_enable_reach_src_yaw_nico_sight_on(float targetAngle, uint8_t* outAngle, uint8_t* cameraWork) {
    AOM_MOD_HOOK(is_enable_reach_src_yaw_nico_sight_on, targetAngle, outAngle, cameraWork);
    if (outAngle != nullptr) {
        *reinterpret_cast<int32_t*>(outAngle) = 0;
    }

    ::gamecore::SightOnWork* const work = reinterpret_cast<::gamecore::SightOnWork*>(cameraWork);
    int32_t cameraState = work->yawLimitOn;
    if (cameraState != 1) {
        // 0x4016e418 `addiu v0,zero,1` precedes the branch and nothing on the taken path
        // rewrites v0, so this early exit returns TRUE, not false.
        return true;
    }

    // Get source object from camera work +4 (0x4016e42c `lw a1,4(s0)` -- a 4-byte PS2 pointer)
    uint32_t srcObj = work->charaObj;

    // Calculate vector and normalize (stack buffer at sp+0x00, sp+0x10, sp+0x14)
    uint8_t stackBuf[32];
    *reinterpret_cast<float*>(stackBuf + 0x14) = 0.0f;
    *reinterpret_cast<float*>(stackBuf + 0x10) = 0.0f;

    ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(stackBuf), static_cast<int32_t>(srcObj));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(reinterpret_cast<float*>(stackBuf + 0x10),
                                                   reinterpret_cast<float*>(stackBuf + 0x14),
                                                   reinterpret_cast<const float*>(stackBuf));

    float vecX = *reinterpret_cast<float*>(stackBuf + 0x10);

    // Get angle thresholds from camera work
    float threshold1 = work->yawLimitCenter;
    float angle1 = ::manager::GAMEUTIL_increase_yaw(vecX, threshold1, nullptr);

    int32_t cameraMode = work->useAltPosLimit;
    float angle2;
    if (cameraMode == 1) {
        float threshold2 = work->yawPosLimitAlt;
        angle2 = ::manager::GAMEUTIL_increase_yaw(vecX, threshold2, nullptr);
    } else {
        float threshold2 = work->yawPosLimit;
        angle2 = ::manager::GAMEUTIL_increase_yaw(vecX, threshold2, nullptr);
    }

    int32_t cameraType = work->useAltNegLimit;
    float angle3;
    if (cameraType == 1) {
        float threshold3 = work->yawNegLimitAlt;
        angle3 = ::manager::GAMEUTIL_increase_yaw(vecX, threshold3, nullptr);
    } else {
        float threshold3 = work->yawNegLimit;
        angle3 = ::manager::GAMEUTIL_increase_yaw(vecX, threshold3, nullptr);
    }

    // Check if within range
    bool inRange = ::manager::GAMEUTIL_is_between_yaw_and_yaw_extend_abs(targetAngle, angle1, angle2, angle3) != 0;
    if (inRange) {
        return true;
    }

    if (outAngle == nullptr) {
        return false;
    }

    // Calculate angle differences
    float diff1 = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(angle2, targetAngle);
    float diff2 = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(angle3, targetAngle);

    // Get absolute values
    float absDiff1 = (diff1 < 0.0f) ? -diff1 : diff1;
    float absDiff2;
    if (diff2 < 0.0f) {
        absDiff2 = -diff2;
        // Check which is smaller
        if (absDiff1 < absDiff2) {
            *reinterpret_cast<float*>(outAngle) = diff1;
        } else {
            *reinterpret_cast<float*>(outAngle) = diff2;
        }
    } else {
        // diff2 >= 0.  0x4016e554 is BC1FL, so its `swc1 f2` delay slot runs only when
        // (absDiff1 < diff2) is FALSE; the fall-through at 0x4016e55c stores f20 = diff1.
        if (absDiff1 < diff2) {
            *reinterpret_cast<float*>(outAngle) = diff1;
        } else {
            *reinterpret_cast<float*>(outAngle) = diff2;
        }
    }

    return false;
}
