#pragma once

#include "../game_util/game_util_decls.h"
#include "../script/character_work_struct.h"

namespace gamecore {
// Exact port of initInterestWork (RETAIL GAMECORE 0x40222F68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40200168 -- also zeroes the new +0xC word; +8 is still -1
// UPGRADED: mods -- initInterestWork is hookable
inline void initInterestWork(const void* param1, void* work) {
    AOM_MOD_HOOK(initInterestWork, param1, work);
    InterestWork* w = static_cast<InterestWork*>(work);
    w->isSmallAnimal = 0;
    w->pathId = -1;
    w->interestRec = 0;
    w->elapsedTime = 0.0f;
}

// Exact port of getInterestExec (PREVIEW GAMECORE 0x40200180).
// UPGRADED: mods -- getInterestExec is hookable
inline std::int32_t getInterestExec(const void* work) {
    AOM_MOD_HOOK(getInterestExec, work);
    return static_cast<const InterestWork*>(work)->interestRec != 0 ? 1 : 0;
}

}  // namespace gamecore
