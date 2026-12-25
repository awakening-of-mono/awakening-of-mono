#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/animation/gaze_ik_work_struct.h"

namespace gamecore {

// Exact port of setRatioGazeIKWork (RETAIL GAMECORE 0x402285C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402056B0 -- a changed ratio sets +0x70 to 1.0 first
// UPGRADED: mods -- setRatioGazeIKWork is hookable
inline void setRatioGazeIKWork(::manager::CharacterClass* aiWork, float ratioY, float ratioXNeg, float ratioXPos) {
    AOM_MOD_HOOK(setRatioGazeIKWork, aiWork, ratioY, ratioXNeg, ratioXPos);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::manager::GazeIKWork* const gaze = ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork);
        if (!(gaze->limitRatioY == ratioY && gaze->limitRatioXNeg == ratioXNeg && gaze->limitRatioXPos == ratioXPos))
            gaze->returnWeight = 1.0f;
        gaze->limitRatioXPos = ratioXPos;
        gaze->limitRatioY = ratioY;
        gaze->limitRatioXNeg = ratioXNeg;
    }
}

// Exact port of setGoingAngleGazeIKWork (RETAIL GAMECORE 0x40228620)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402056D0 -- character class offsets
// UPGRADED: mods -- setGoingAngleGazeIKWork is hookable
inline void setGoingAngleGazeIKWork(::manager::CharacterClass* aiWork, float goingAngle) {
    AOM_MOD_HOOK(setGoingAngleGazeIKWork, aiWork, goingAngle);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->goingAngle = goingAngle;
    }
}

// Exact port of setGazeDirGazeIKWork (RETAIL GAMECORE 0x40228638)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402056E8 -- character class offsets
// UPGRADED: mods -- setGazeDirGazeIKWork is hookable
inline void setGazeDirGazeIKWork(::manager::CharacterClass* aiWork, const void* dirVec4) {
    AOM_MOD_HOOK(setGazeDirGazeIKWork, aiWork, dirVec4);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        const uint32_t* src = reinterpret_cast<const uint32_t*>(dirVec4);
        uint32_t* dest =
            reinterpret_cast<uint32_t*>(::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->gazeDir);
        dest[0] = src[0];
        dest[1] = src[1];
        dest[2] = src[2];
        dest[3] = src[3];
    }
}

// Exact port of setSubParamGazeIKWork (RETAIL GAMECORE 0x40228658)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205708 -- character class offsets
// UPGRADED: mods -- setSubParamGazeIKWork is hookable
inline void setSubParamGazeIKWork(::manager::CharacterClass* aiWork, uint32_t subParam) {
    AOM_MOD_HOOK(setSubParamGazeIKWork, aiWork, subParam);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->subParam = subParam;
    }
}

// Exact port of setGazeModeGazeIKWork (RETAIL GAMECORE 0x40228670)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205720 -- character class offsets
// UPGRADED: mods -- setGazeModeGazeIKWork is hookable
inline void setGazeModeGazeIKWork(::manager::CharacterClass* aiWork, uint32_t mode) {
    AOM_MOD_HOOK(setGazeModeGazeIKWork, aiWork, mode);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->gazeMode = static_cast<int32_t>(mode);
    }
}

// Exact port of setExecRootQuatGazeIKWork (RETAIL GAMECORE 0x40228688)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205738 -- character class offsets
// UPGRADED: mods -- setExecRootQuatGazeIKWork is hookable
inline void setExecRootQuatGazeIKWork(::manager::CharacterClass* aiWork, uint32_t execRootQuat) {
    AOM_MOD_HOOK(setExecRootQuatGazeIKWork, aiWork, execRootQuat);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->execRootQuat = static_cast<int32_t>(execRootQuat);
    }
}

// Exact port of setExecGazeIKWork (RETAIL GAMECORE 0x402286A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205750 -- character class offsets
// UPGRADED: mods -- setExecGazeIKWork is hookable
inline void setExecGazeIKWork(::manager::CharacterClass* aiWork, uint32_t exec) {
    AOM_MOD_HOOK(setExecGazeIKWork, aiWork, exec);
    uint32_t gazeIKWork = aiWork->workModules[0];
    if (gazeIKWork != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWork)->exec = static_cast<int32_t>(exec);
    }
}

// Exact port of updateGazeIKWork (RETAIL GAMECORE 0x402286B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205768 -- character class offsets
// UPGRADED: mods -- updateGazeIKWork is hookable
inline void updateGazeIKWork(::manager::CharacterClass* aiWork, const float* src) {
    AOM_MOD_HOOK(updateGazeIKWork, aiWork, src);
    uint32_t gazeIKWorkAddr = aiWork->workModules[0];
    if (gazeIKWorkAddr != 0) {
        ::manager::GazeIKWork* const gazeIKWork = ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(gazeIKWorkAddr);
        gazeIKWork->targetPos[0] = src[0];
        gazeIKWork->targetPos[1] = src[1];
        gazeIKWork->targetPos[2] = src[2];
        gazeIKWork->targetPos[3] = src[3];
        gazeIKWork->targetPos[3] = 1.0f;  // Force W component to 1.0
    }
}

}  // namespace gamecore
