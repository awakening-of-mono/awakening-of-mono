#pragma once

#include <cstdint>
#include "game_flags.h"  // _gameFlagChk
#include "../boss/boss_status_struct.h"
#include "../boot/game_object_status_struct.h"

// bossStatBootChk: is the active boss "booted"?
// Returns 1 if active, object resolves, and boot flag set; 0 if flag clear; -1 if none/invalid.
namespace gamecore {

// gStatGetGObjAdrs — GAMECORE 0x40116D20 (faithful 1-instruction leaf).
//   Disasm: jr ra ; lw v0,12(a0)  ->  return *(int*)(param + 0xC).
//   Resolves a BossStatus gobjRef cell to its object address (or 0).
// Exact port of gStatGetGObjAdrs (PREVIEW GAMECORE 0x40116d20)
// UPGRADED: mods -- gStatGetGObjAdrs is hookable
inline std::intptr_t gStatGetGObjAdrs(std::uint32_t param) {
    AOM_MOD_HOOK(gStatGetGObjAdrs, param);
    return static_cast<std::intptr_t>(::kernel::ps2mem::ps2ptr<const GameObjectStatus>(param)->gobjAdrs);
}

// Exact port of bossStatBootChk (RETAIL GAMECORE 0x40110668)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FBA8 -- boss status row: object ref at +0xE8, boot flag at +0x1C
// UPGRADED: mods -- bossStatBootChk is hookable
inline std::int32_t bossStatBootChk() {
    AOM_MOD_HOOK(bossStatBootChk);
    extern int bossStatGetActiveBoss();

    std::intptr_t status =  // s0 = v0 (widen int handle)
        static_cast<std::intptr_t>(static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss()));
    ::gamecore::BossStatus* const statusObj = reinterpret_cast<::gamecore::BossStatus*>(status);
    if (status == 0)
        return -1;  // beq s0,zero

    const BossStatus* const row = statusObj;
    std::uint32_t objRef = row->gameObjRef;  // lw v0,232(s0)
    if (objRef == 0)
        return -1;  // beq v0,zero

    if (gStatGetGObjAdrs(objRef) == 0)
        return -1;  // beql v0,zero

    std::uint32_t flag = static_cast<std::uint32_t>(_gameFlagChk(  // jal _gameFlagChk, a0 = *(s0+0x1C)
        row->bootFlag));
    return (flag != 0) ? 1 : 0;  // sltu v0,zero,v0
}

}  // namespace gamecore
