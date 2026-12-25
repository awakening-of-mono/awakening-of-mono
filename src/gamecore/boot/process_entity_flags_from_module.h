#pragma once
#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below
#include "../boss/boss_status_struct.h"
#include "game_object_status_struct.h"

namespace gamecore {

extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (runtime-linked import)

// Exact port of processEntityFlagsFromModule (RETAIL GAMECORE 0x4010FFE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010F350 -- boss status row: one object ref at +0xE8 (preview +0xB0 and +0xB4), defeat flag at +0x18
// UPGRADED: mods -- processEntityFlagsFromModule is hookable
inline void processEntityFlagsFromModule(const ::kernel::SheetHeader* moduleBase) {
    AOM_MOD_HOOK(processEntityFlagsFromModule, moduleBase);
    using ::kernel::ps2mem::ps2ptr;

    const std::uint32_t marker = static_cast<std::uint32_t>(DldSysUndefSymbol);  // 40110050 / 60
    const std::uint32_t importBase =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));  // 40110020 / 64

    std::int32_t i = 0;                                                 // 4010fff0
    std::int32_t count = static_cast<std::int32_t>(moduleBase->count);  // 4011000c
    std::uint32_t row = moduleBase->dataAdrs;                           // 40110014 (delay slot)
    if (count <= 0) {                                                   // 40110010 blez
        return;
    }

    for (;;) {
        const GameObjectStatus* const rec = ps2ptr<const GameObjectStatus>(row);
        const std::uint32_t word = rec->bossStatusRef.word;                                 // 40110030
        const std::uint32_t backOffset = word & ::kernel::ps2mem::kBackRefOffsetMask;       // 40110034
        std::uint32_t owner = 0;                                                            // 40110048
        if (backOffset != 0) {                                                              // 40110038
            owner = static_cast<std::uint32_t>(*ps2ptr<std::int32_t>((row - backOffset)));  // 4011003c / 44
        }
        std::uint32_t rowOwner = 0;           // 4011005c
        if (owner != 0 && owner != marker) {  // 4011004c / 54
            rowOwner = owner;                 // 40110058
        }

        const bool process = (marker == importBase)           // 40110068
                                 ? (rowOwner == 0)            // 40110080 bnel
                                 : (rowOwner == importBase);  // 40110070

        if (process) {
            // Second resolution of the SAME word, 0x4011008C..0x401100CC — the binary really
            // does recompute it rather than reuse `owner`.
            std::uint32_t owner2 = 0;                                                            // 401100a0
            if (backOffset != 0) {                                                               // 4011008c
                owner2 = static_cast<std::uint32_t>(*ps2ptr<std::int32_t>((row - backOffset)));  // 40110090 / 98
            }
            ::gamecore::BossStatus* gobj =
                ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(0));  // 401100d0
            if (owner2 != 0 && owner2 != marker) {                                                // 401100a4 / ac
                const ::kernel::SheetHeader* const owner2Hdr = ps2ptr<const ::kernel::SheetHeader>(owner2);
                const ::kernel::SheetType* const descriptor = owner2Hdr->type.get();  // 401100b4
                const std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                            ::kernel::ps2mem::kBackRefIndexMask;  // 401100b0 / b8
                const std::uint32_t base = owner2Hdr->dataAdrs;                   // 401100bc
                const std::uint32_t size = descriptor->recordSize;                // 401100c0
                gobj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(
                    static_cast<std::uint32_t>(base + index * size));  // 401100c4 / cc
            }

            // 401100d8 bnel: a row of another type skips straight to the loop test, its ++i in
            // the likely delay slot, so the count is reloaded on the 0x303 arm only.
            if (static_cast<std::uint32_t>(rec->kind) == CHECKPOINT_TYPE_BOSS) {  // 401100d4 / d8
                BossStatus* const status = gobj;
                status->gameObjRef = row;                              // 401100e0
                _gameFlagSet(status->deadFlag);                        // 401100e4 / e8
                count = static_cast<std::int32_t>(moduleBase->count);  // 401100ec
            }
        }

        ++i;                 // 4011007c / 40110084 / 401100dc / 401100f0
        if (!(i < count)) {  // 401100f4 / f8
            break;
        }
        row += 20u;  // 401100fc
    }
}

}  // namespace gamecore
