#pragma once

#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below
#include "../boss/boss_status_struct.h"
#include "../stage/stage_data_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// The second resolved-import descriptor this file needs, defined in src/link/link_globals.cpp
// beside g_bossStatusBase.  Declared in the ENCLOSING namespace, not block scope, so audits see it.
extern std::uint32_t* g_gameObjectStatusBase;  // &SH_GameObjectStatusDEFAULT (runtime-linked)

extern void processEntityFlagsFromModule(const ::kernel::SheetHeader* moduleBase);  // 0x4010F350, above
extern void _gameWorkSet(std::int32_t index, std::int32_t value);                   // 0x40112FD8
extern void _gameFlagSet(int bitIndex);                                             // 0x40112EE0
extern void _gameFlagCls(std::uint32_t id);                                         // 0x40112F20
extern void setBossClearCnt(std::int32_t count);                                    // 0x40113168
// Exact port of bossStatInit (RETAIL GAMECORE 0x40110128)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010F4A8 -- boss status rows are 0xEC bytes, back-reference at +0x24
// UPGRADED: mods -- bossStatInit is hookable
extern "C" inline void bossStatInit() {
    AOM_MOD_HOOK(bossStatInit);
    using ::kernel::ps2mem::ps2ptr;

    const std::uint32_t marker = static_cast<std::uint32_t>(DldSysUndefSymbol);  // 4011015c

    // 4011012c/b4 a0 = &SH_GameObjectStatusDEFAULT / 40110160 xor / 40110168 movz -- the movz is
    // the jal's delay slot, so the argument is decided before the call is taken.
    const std::uint32_t gobjBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_gameObjectStatusBase));
    processEntityFlagsFromModule(
        ps2ptr<const ::kernel::SheetHeader>((marker == gobjBase) ? 0u : gobjBase));  // 40110164

    _gameWorkSet(8, -1);  // 40110170

    // 40110178..40110188: s1 = &SH_BossStatusDEFAULT unless that IS the marker, in which case it
    // stays the 0 it was initialised to at 0x4010F4BC.
    const std::uint32_t bossBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    const std::uint32_t statusBase = (marker != bossBase) ? bossBase : 0u;  // 40110188

    std::int32_t count = static_cast<std::int32_t>(ps2ptr<const ::kernel::SheetHeader>(statusBase)->count);  // 4011018c
    std::uint32_t row = ps2ptr<const ::kernel::SheetHeader>(statusBase)->dataAdrs;                           // 40110194
    if (count > 0) {                                                                               // 40110190 blez
        std::int32_t i = 0;                                                                        // 40110144
        for (;;) {
            // The row's packed back-reference: low 18 bits = byte offset back to the owning
            // module descriptor, bits 18..29 = row index.
            const std::uint32_t linkAddr = row + offsetof(BossStatus, stageRef);       // 401101a0
            const std::uint32_t word = *ps2ptr<std::uint32_t>(linkAddr);               // 401101a4
            const std::uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;    // 401101a8
            std::uint32_t owner = 0;                                                   // 401101c0
            if (back != 0u) {                                                          // 401101ac
                owner = *ps2ptr<std::uint32_t>((linkAddr - back));                     // 401101b0/538
            }
            std::uint32_t elem = 0;                                                         // 401101f0
            if (owner != 0u && owner != marker) {                                           // 401101c4/54c
                const std::uint32_t descriptor = ps2ptr<const ::kernel::SheetHeader>(owner)->type.addr;  // 401101d4
                const std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                            ::kernel::ps2mem::kBackRefIndexMask;                         // 401101d0/558
                const std::uint32_t base = ps2ptr<const ::kernel::SheetHeader>(owner)->dataAdrs;         // 401101dc
                const std::uint32_t stride = ps2ptr<const ::kernel::SheetType>(descriptor)->recordSize;  // 401101e0
                elem = base + index * stride;                                               // 401101e4/56c
            }
            // 401101f8 `lw a0,12(v0)` is the branch's ALWAYS-RUN delay slot: the flag id is read
            // on BOTH arms, and from `elem`, which is 0 on the unresolved path.
            const std::int32_t flagId =
                static_cast<std::int32_t>(ps2ptr<const ::gamecore::StageData>(elem)->loadBlockFlag);
            if (row != 0u) {           // 401101f4
                _gameFlagSet(flagId);  // 40110210
            } else {
                _gameFlagCls(static_cast<std::uint32_t>(flagId));  // 401101fc
            }
            // RELOADED every iteration on BOTH arms (40110208 / 40110218) -- the flag callees can
            // mutate the count, so this is not hoisted.
            count = static_cast<std::int32_t>(ps2ptr<const ::kernel::SheetHeader>(statusBase)->count);
            ++i;                        // 4011021c
            row += sizeof(BossStatus);  // 40110228
            if (!(i < count)) {         // 40110220/5a4
                break;
            }
        }
    }

    setBossClearCnt(0);  // 40110230/5c8
}

}  // namespace gamecore
