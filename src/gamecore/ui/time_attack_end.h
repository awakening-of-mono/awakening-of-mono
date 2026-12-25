#pragma once

#include "../game_util/game_util_decls.h"

namespace gamecore {
// Exact port of time_attack_end (RETAIL GAMECORE 0x4012E3E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A570 -- also clears gstatKaisouMode
// UPGRADED: mods -- time_attack_end is hookable
inline void time_attack_end() {
    AOM_MOD_HOOK(time_attack_end);
    reinterpret_cast<uint32_t&>(::gstatTimeAttackMode()) = 0;  // gstatTimeAttackMode, 4012e3e8
    reinterpret_cast<uint32_t&>(gstatKaisouMode()) = 0;        // gstatKaisouMode, 4012e3f0
}

}  // namespace gamecore
