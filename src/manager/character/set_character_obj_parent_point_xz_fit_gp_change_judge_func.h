#pragma once

#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"
#include "character_class_struct.h"

namespace manager {
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);  // game_util/pitch.h
inline float GAMEUTIL_increase_yaw_limit_clip_extend(int p1, uint32_t p2, uint32_t p3, int p4, float baseYaw,
                                                     float offsetYaw, float maxYaw,
                                                     float minYaw);  // MANAGER 0x402051C8
}

namespace manager {

// Exact port of SetCharacterObjParentPointXZFitGpChangeJudgeFunc (RETAIL MANAGER 0x40247D88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243880 -- character class offsets
// UPGRADED: mods -- SetCharacterObjParentPointXZFitGpChangeJudgeFunc is hookable
inline void SetCharacterObjParentPointXZFitGpChangeJudgeFunc(std::uint8_t* charObj, std::uint32_t func,
                                                             std::uint8_t flag) {
    AOM_MOD_HOOK(SetCharacterObjParentPointXZFitGpChangeJudgeFunc, charObj, func, flag);
    const std::uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(charObj)->type;
    // movz: any other type leaves a null base, and the two stores land in page 0.
    std::uint8_t* base = ::kernel::ps2mem::ps2ptr<std::uint8_t>(0u);
    ::manager::CharacterClass* baseObj = reinterpret_cast<::manager::CharacterClass*>(base);
    if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        base = charObj + 0x90;
        baseObj = reinterpret_cast<::manager::CharacterClass*>(base);
    }
    baseObj->parentPointXZFitGpChangeFlag = flag;
    baseObj->parentPointXZFitGpChangeJudgeFunc = func;
}

}  // namespace manager
