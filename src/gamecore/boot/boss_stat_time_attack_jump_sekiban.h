#pragma once

#include "gcmaingp_task_decl.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below
#include "../boss/boss_status_struct.h"

namespace gamecore {
extern std::int32_t _gameWorkChk(int index);
extern void setPlayerMaxGrip(float val);
int bossStatGetActiveBoss();
// Exact port of bossStatTimeAttackJumpSekiban (RETAIL GAMECORE 0x401108F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010F8F8 -- 0xEC rows: max HP/grip from the active row's +0xBC/+0xC0, set unconditionally; skipped in kaisou mode; no _gameFWorkSet
// UPGRADED: mods -- bossStatTimeAttackJumpSekiban is hookable
inline void bossStatTimeAttackJumpSekiban(std::uint32_t param) {
    AOM_MOD_HOOK(bossStatTimeAttackJumpSekiban, param);
    using ::kernel::ps2mem::ps2ptr;

    reinterpret_cast<std::uint32_t&>(bossStatusRowIndex()) = param;  // 401108f4 / f8

    processEntityGameFlags();  // 40110904

    if (gstatKaisouMode() == 0) {  // 40110910 gstatKaisouMode
        // 4011091c..4011099c is bossStatGetActiveBoss inlined (the _gameWorkChk(8) row cache).
        ::gamecore::BossStatus* const row =
            ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(bossStatGetActiveBoss()));
        setPlayerMaxHp(row->fightMaxHp);      // 401109a0 / a4
        setPlayerMaxGrip(row->fightMaxGrip);  // 401109a8 / ac
    }

    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_JUMP_SEKIBAN")));  // 401109b8 / c0
}

}  // namespace gamecore
