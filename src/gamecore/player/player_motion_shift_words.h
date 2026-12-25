#pragma once

#include <cstdint>
#include "../script/character_work_struct.h"

// Forward declarations

// Exact port of foodTakeBeginStashItem (RETAIL GAMECORE 0x4017BBF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172A80 -- character work offsets (SCRFoodTakeBegin forms the retail address)
// UPGRADED: mods -- foodTakeBeginStashItem is hookable
inline void foodTakeBeginStashItem(void* ctx) {
    AOM_MOD_HOOK(foodTakeBeginStashItem, ctx);
    ::gamecore::PlayerWork* work = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));
    int32_t val = work->itemCurrent;
    work->itemCurrent = 0;
    work->itemPrevious = val;
}

namespace gamecore {
extern void setFullPower();
}  // ported at 0x4011ba20
// Exact port of playerFullPowerMotionShift (PREVIEW GAMECORE 0x40172ef8), unnamed FUN_40172ef8
// Name invented: not in the binary
// UPGRADED: mods -- playerFullPowerMotionShift is hookable
inline void playerFullPowerMotionShift() {
    AOM_MOD_HOOK(playerFullPowerMotionShift);
    ::gamecore::setFullPower();
}

#include "player_common.h"
// === end transitional wrapper ===
