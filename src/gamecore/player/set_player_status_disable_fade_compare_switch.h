#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// Exact port of setPlayerStatusDisableFadeCompareSwitch (RETAIL GAMECORE 0x401BF270):
// UPGRADED: mods -- setPlayerStatusDisableFadeCompareSwitch is hookable
inline void setPlayerStatusDisableFadeCompareSwitch(int32_t disable) {
    AOM_MOD_HOOK(setPlayerStatusDisableFadeCompareSwitch, disable);
    playerStatusDisableFadeCompare() = disable;  // 401bf278
}

}  // namespace gamecore
