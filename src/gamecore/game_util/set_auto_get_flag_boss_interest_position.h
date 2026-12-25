#pragma once

#include "game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// Exact port of GAMEUTIL_set_auto_get_flag_boss_interest_position (PREVIEW GAMECORE 0x40109270)
// UPGRADED: mods -- GAMEUTIL_set_auto_get_flag_boss_interest_position is hookable
inline void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag) {
    AOM_MOD_HOOK(GAMEUTIL_set_auto_get_flag_boss_interest_position, flag);
    bossInterestAutoGetFlag() = flag;
}

}  // namespace gamecore
