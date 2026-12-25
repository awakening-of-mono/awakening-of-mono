#pragma once
#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRConditionPlayerInSight (RETAIL GAMECORE 0x4021E9A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC6D0 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerInSight is hookable
inline int SCRConditionPlayerInSight(const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionPlayerInSight, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return scrWork->playerInSight;
}

// Exact port of SCRConditionPlayerInLost (RETAIL GAMECORE 0x4021E9C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC6F0 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerInLost is hookable
inline bool SCRConditionPlayerInLost(const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionPlayerInLost, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return scrWork->playerInSight == 0;
}

// Exact port of SCRConditionInstantaneousPlayerInSight (RETAIL GAMECORE 0x4021E9F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC718 -- script control work offsets
// UPGRADED: mods -- SCRConditionInstantaneousPlayerInSight is hookable
inline bool SCRConditionInstantaneousPlayerInSight(const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionInstantaneousPlayerInSight, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return static_cast<const int64_t>(scrWork->sight) != 0;
}

// Exact port of SCRConditionOverDistanceToPlayerWorldXZ (RETAIL GAMECORE 0x4021EA18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC740 -- script control work offsets
// UPGRADED: mods -- SCRConditionOverDistanceToPlayerWorldXZ is hookable
inline bool SCRConditionOverDistanceToPlayerWorldXZ(float threshold, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionOverDistanceToPlayerWorldXZ, threshold, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return threshold <= scrWork->distToPlayerWorldXZ;
}

// Exact port of SCRConditionLessDistanceToPlayerWorldXZ (RETAIL GAMECORE 0x4021EA50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC778 -- script control work offsets
// UPGRADED: mods -- SCRConditionLessDistanceToPlayerWorldXZ is hookable
// UNRECOVERABLE: the source-level ORDER of scriptObj against threshold -- a0 is a GPR, f12 an FP
// register, and the PS2-EABI pools are INDEPENDENT, so either order is byte-identical.  CHOICE:
// object first, matching the rest of the restored set (see the sibling's note for the
// tie-breaker).  The 1-argument getSCRDataCtrlWork spelling is already used at :126 and :153.
inline bool SCRConditionLessDistanceToPlayerWorldXZ(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionLessDistanceToPlayerWorldXZ, scriptObj, threshold);
    const ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(scriptObj);
    return scrWork->distToPlayerWorldXZ <= threshold;
}

// Exact port of SCRConditionOverDistanceToPlayerWorld (RETAIL GAMECORE 0x4021EA88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC7B0 -- script control work offsets
// UPGRADED: mods -- SCRConditionOverDistanceToPlayerWorld is hookable
// UNRECOVERABLE: the source-level ORDER of scriptObj against threshold -- a0 is a GPR, f12 an FP
//   register, and the PS2-EABI pools are INDEPENDENT, so either order is byte-identical.  CHOICE:
//   object first, matching the sibling at :119 and the rest of the restored set.
inline bool SCRConditionOverDistanceToPlayerWorld(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionOverDistanceToPlayerWorld, scriptObj, threshold);
    const ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(scriptObj);
    return threshold <= scrWork->distToPlayerWorld;
}

// Exact port of SCRConditionLessDistanceToPlayerWorld (RETAIL GAMECORE 0x4021EAC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC7E8 -- script control work offsets
// UPGRADED: mods -- SCRConditionLessDistanceToPlayerWorld is hookable
// UNRECOVERABLE: the order of scriptObj (a0) against threshold (f12) -- independent EABI pools.
//   CHOICE: object first, as the OverDistance twin above.
inline bool SCRConditionLessDistanceToPlayerWorld(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionLessDistanceToPlayerWorld, scriptObj, threshold);
    const ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(scriptObj);
    return scrWork->distToPlayerWorld <= threshold;
}

// Exact port of SCRConditionAnglePlayerWorldXZ (RETAIL GAMECORE 0x4021EAF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC820 -- script control work offsets; one multiply by pi/180 (0x3C8EFA35)
// UPGRADED: mods -- SCRConditionAnglePlayerWorldXZ is hookable
inline bool SCRConditionAnglePlayerWorldXZ(float degrees, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionAnglePlayerWorldXZ, degrees, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    float angle = scrWork->anglePlayerWorldXZ;
    if (angle < 0.0f)
        angle = -angle;
    return angle <= degrees * 0.0174532924f;
}

}  // namespace gamecore
