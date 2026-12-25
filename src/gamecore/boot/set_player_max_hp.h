#pragma once

#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below

namespace gamecore {
extern void _gameFWorkSet(std::int32_t index, float value);  // 0x40112FF0

// Exact port of setPlayerMaxHp (RETAIL GAMECORE 0x4011E9D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B4E0 -- clamps to at most 570 before setting work 11
// UPGRADED: mods -- setPlayerMaxHp is hookable
inline void setPlayerMaxHp(float maxHp) {
    AOM_MOD_HOOK(setPlayerMaxHp, maxHp);
    float v = 570.0f;    // 0x440E8000
    if (!(v < maxHp)) {  // c.olt.s f0,f12 ; bc1t
        v = maxHp;
    }
    _gameFWorkSet(11, v);  // tail call
}

}  // namespace gamecore
