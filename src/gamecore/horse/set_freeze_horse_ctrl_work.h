#pragma once
#include "../motion/move_ctrl_work_struct.h"

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// --- Horse Control Work ---

// Exact port of setFreezeHorseCtrlWork (RETAIL GAMECORE 0x4020B220)
// UPGRADED: mods -- setFreezeHorseCtrlWork is hookable
// Sets freeze flag at offset 0x3c (60) in horse control work.
// RETAIL-ONLY: not present in preview build.
inline void setFreezeHorseCtrlWork(intptr_t work, int32_t freeze) {
    AOM_MOD_HOOK(setFreezeHorseCtrlWork, work, freeze);
    reinterpret_cast<::gamecore::HorseCtrlWork*>(work)->freeze = freeze;
}

}  // namespace gamecore
