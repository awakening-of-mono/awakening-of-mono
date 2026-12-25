#pragma once
#include "script_conditions_decls.h"
#include "../../path/reset_passage_work.h"  // gamecore::resetPassageWork(void*) = 0x401DABC0
#include "../../../manager/character/character_class_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../../boss/boss_chara_work_struct.h"
#include "../../camera/camera_control_block_struct.h"

namespace gamecore {

// Exact port of act_look_at_ofst_cut_camera_place_status (RETAIL GAMECORE 0x401DA288)
// UPGRADED: mods -- act_look_at_ofst_cut_camera_place_status is hookable
// RETAIL-ONLY act_look_at_ofst_cut_camera_place_status
// (retail 0x401DA288 .. 0x401DA314, 36 instructions).
inline int32_t act_look_at_ofst_cut_camera_place_status(uint8_t* placeStatus) {
    AOM_MOD_HOOK(act_look_at_ofst_cut_camera_place_status, placeStatus);
    const ::gamecore::ColPlaneInfoFilter* const p =
        &reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(placeStatus)->colPlaneInfoFilterD0;  // 401da288

    const uint64_t raw = p->colAttr;
    if (p->exist != 1) {
        return 0;  // 401da2b0 v1 = 0 -> 401da2b8/310
    }
    // 401da29c/2a0/2a8: tag = raw & (0xF000 << 30)
    const uint64_t tag = raw & ::manager::kCollisionAttrCamOptMask;

    const uint64_t kC = ::manager::kCollisionCamOptNoNearUpLookAtOfstCut;  // 401da2c0/2c4
    if (tag == kC)
        return 1;                                                  // 401da2c8 -> 401da308/30c
    if (kC < tag) {                                                // 401da2d0 sltu (UNSIGNED)
        const uint64_t kD = ::manager::kCollisionCamOptRayThroughLookAtOfstCut;  // 401da2f8/2fc
        return (tag == kD) ? 1 : 0;                                // 401da300 bnel -> 30c / 304
    }
    const uint64_t kB = ::manager::kCollisionCamOptLookAtOfstCut;  // 401da2dc/2e0
    if (tag == kB)
        return 1;  // 401da2e4 -> 401da308/30c
    return 0;      // 401da2ec/2f0
}

// Exact port of getWayFinish (RETAIL GAMECORE 0x401F9450)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA288 -- script control work offsets
// UPGRADED: mods -- getWayFinish is hookable
inline bool getWayFinish(int pathWorkRaw) {
    AOM_MOD_HOOK(getWayFinish, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    if (pathWork->wayFinish == 0) {
        return false;
    }
    return (pathWork->passageCount == 0);
}

// Exact port of forceSetWayFinish (RETAIL GAMECORE 0x401FA558)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB5C0 -- script control work offsets
// UPGRADED: mods -- forceSetWayFinish is hookable
inline int32_t forceSetWayFinish(int pathWorkRaw) {
    AOM_MOD_HOOK(forceSetWayFinish, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    if (pathWork->userPathMode != kUserPathModeAttain) {
        return 0;
    }
    if (pathWork->passageCount != 1) {
        return 0;
    }
    // reinterpret_cast pins the void* overload; a bare `int` would bind the
    // declared-but-undefined gamecore::resetPassageWork(int).
    resetPassageWork(pathWork);
    pathWork->wayFinish = 1;
    return 1;
}

// --- Time-based conditions ---
// All compare a timer field from getSCRDataCtrlWork against a threshold.

// --- Distance conditions ---

// --- Angle conditions ---

// --- Value conditions ---

// --- Player sight conditions ---

// --- Player stat conditions ---

// --- Boss life conditions ---

// --- Hint/play count conditions ---

// --- Boss-specific conditions (read from GetSCRCharaAIWorkPtr offsets) ---

inline uint64_t SCRGetFirstObj(uint32_t listAddr);
// Exact port of SCRSetCrackAnimTimer (RETAIL GAMECORE 0x401CB610)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2B48 -- the timer at AI work +0x41CC (preview +0x418C), the group gcGlobalVar+0x2B8 (preview +0x270)
// UPGRADED: mods -- SCRSetCrackAnimTimer_retail is hookable
inline void SCRSetCrackAnimTimer_retail() {
    AOM_MOD_HOOK(SCRSetCrackAnimTimer_retail);
    extern void* GetSCRCharaAIWorkPtr(void* obj);  // retail 0x40194728, preview 0x401872F0

    void* obj = reinterpret_cast<void*>(
        SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));
    if (obj == nullptr)
        return;

    // 0x401cb648, the delay slot of the GetCharacterClass call, captures the PREVIOUS v0 into s1,
    // so the +0x41cc timer is on the AI work and the +0x690 flags are on the character class.
    void* aiWork = GetSCRCharaAIWorkPtr(obj);  // 401cb638 -> s1
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 401cb644 reloc 'GetCharacterClass'

    uint64_t stateFlags = charClass->parentColAttr;
    uint64_t maskedFlags = stateFlags & ::manager::kCollisionAttrEventMask;  // 401cb654 `lui v1,0x01e0`

    float* counter = &reinterpret_cast<::gamecore::TortoiseWork*>(aiWork)->crackAnimTimer;

    if (maskedFlags == 0x00200000ull) {  // 401cb650 `lui v0,0x0020`
        *counter = ::vu0::ps2_fadd(*counter, 0.5f);
    } else {
        *counter = 0.0f;
    }

    if (*counter > 5.0f) {
        *counter = 5.0f;
    }
}
}  // namespace gamecore
