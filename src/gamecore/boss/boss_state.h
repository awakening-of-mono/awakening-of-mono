#pragma once

#include <cstdint>
#include "boss_status_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Forward declarations for callees
extern std::int32_t _gameWorkChk(int index);  // 0x40113038
extern void bossCloudStart();                 // 0x40188290
extern void gStatStartTimeAttack();           // 0x40116D28 (ui/time_attack.h)

// Import-resolution globals (defined in link/link_globals.cpp)
extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (runtime-linked import)
extern int DldSysUndefSymbol;

inline void checkpointSaveWithSeamlessArea();  // save/checkpoint_save_seamless_area.h

// Time attack mode global at gcGlobalVar+0x6B8
inline const int32_t& gstatTimeAttackMode =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::gstatTimeAttackMode));

// Exact port of bossStatGetActiveBoss (RETAIL GAMECORE 0x401106D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FC18 -- rows are 0xEC bytes, and the row of work 8 is cached in two .data cells (index starts at -1)
// UPGRADED: mods -- bossStatGetActiveBoss is hookable
// Un-linked, the import guard collapses to base 0 and the +0x10 read goes through the low-RAM shadow.
int bossStatGetActiveBoss() {
    AOM_MOD_HOOK(bossStatGetActiveBoss);
    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (runtime-linked import)
    extern int DldSysUndefSymbol;

    std::int32_t& cachedIdx = activeBossCachedIdx();
    std::int32_t& cachedRow = activeBossCachedRow();

    const int32_t idx = static_cast<int32_t>(::gamecore::_gameWorkChk(8));  // 401106d8
    if (idx == cachedIdx) {                                                 // 401106ec / f0
        return cachedRow;                                                   // 40110700 (delay slot)
    }
    cachedIdx = idx;  // 4011070c, the delay slot of the bne at 40110708: both arms
    if (idx == -1) {
        cachedRow = 0;  // 4011071c
        return 0;       // 40110714
    }

    const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));  // 40110724/2c
    const uint32_t base = (static_cast<uint32_t>(DldSysUndefSymbol) != importBase) ? importBase : 0u;  // 40110738/44

    const int32_t row = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs) +
                        idx * int32_t{sizeof(BossStatus)};                                     // 40110748 / 54
    cachedRow = row;                                                                           // 40110758
    return row;
}

inline void gameflowSetJumpSekiban(uint32_t value);
inline void bossStatSekibanJumpSetHorsePos(::gamecore::BossStatus* boss);
void aom_coopNoteFightStart(bool horseMoved);  // link/bridges/coop_second_pair.h

// Exact port of bossStatStartDemo (RETAIL GAMECORE 0x4010FD00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FEB8 -- 0xEC rows: flags word +0x50 (bit 0 jump sekiban, bit 2 cloud); no time-attack start
// UPGRADED: coop -- notes the starting player (this context) for the regroup after the intro
// UPGRADED: mods -- bossStatStartDemo is hookable
inline void bossStatStartDemo() {
    AOM_MOD_HOOK(bossStatStartDemo);
    if (AOM_DBG_ON(DiagBoss))
        AOM_DBG_LOG("[boss-trace] bossStatStartDemo");
    using ::kernel::ps2mem::ps2ptr;

    // 4010fd10..4010fd94 is bossStatGetActiveBoss inlined (the _gameWorkChk(8) row cache).
    ::gamecore::BossStatus* const row =
        ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(bossStatGetActiveBoss()));
    gameflowBootBossWait() = 0;  // 4010fd9c gameflowBootBossWait

    std::uint32_t flags = row->flags;  // 4010fda0
    aom_coopNoteFightStart((flags & 1u) != 0);
    if ((flags & 1u) != 0) {        // 4010fda4 / a8 beql
        gameflowSetJumpSekiban(1);  // 4010fdb0
        // 4010fdb8..4010fe4c is bossStatSekibanJumpSetHorsePos inlined.
        bossStatSekibanJumpSetHorsePos(row);
        flags = row->flags;  // 4010fe50
    }
    if (((flags >> 2) & 1u) != 0) {  // 4010fe54 / 58 (the srl is the beql's likely slot on the skip arm)
        bossCloudStart();            // 4010fe64
    }

    checkpointSaveWithSeamlessArea();  // 4010fe6c
}

}  // namespace gamecore

#include "../save/checkpoint_save_seamless_area.h"
