#pragma once
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"
#include "scr_condition_def_struct.h"

extern "C" inline std::int32_t aomcc_scr_execConditionRecord(std::uint32_t ps2CodeWord, std::uint64_t ctx,
                                                             std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                                             std::int64_t t0, std::int64_t t1, std::int64_t t2,
                                                             std::uint32_t t3, std::uint32_t sp0, std::uint32_t sp8,
                                                             float f12, float f13, float f14);  // link_bridges.h

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

// Exact port of execCondition (PREVIEW GAMECORE 0x401FA890)
// UPGRADED: mods -- execCondition is hookable
inline std::int32_t execCondition(std::uint64_t ctx, std::uint64_t entryLink) {
    AOM_MOD_HOOK(execCondition, ctx, entryLink);
    using ::kernel::ps2mem::ps2ptr;
    // ---- 0x401FA8A8..0x401FA900: resolve the packed XFF reference -------------------------
    const std::uintptr_t refAddr = static_cast<std::uintptr_t>(entryLink);
    const std::uint32_t word = *reinterpret_cast<const std::uint32_t*>(refAddr);  // 401fa8a8
    const std::uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;       // 401fa8ac

    std::int32_t container = 0;                                              // 401fa8c8
    if (back != 0u) {                                                        // 401fa8b0
        container = *reinterpret_cast<const std::int32_t*>(refAddr - back);  // 401fa8b8/c0
    }

    std::int32_t record = 0;  // 401fa8d0
    // 401fa8cc `beq a0,zero` and 401fa8dc `beql a0,v1` both land on the v0 = 0 join.
    if (container != 0 && container != DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const sheet =
            ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(container));
        const std::int32_t stride = static_cast<std::int32_t>(sheet->type->recordSize);  // 401fa8e4/f4
        const std::int32_t base = static_cast<std::int32_t>(sheet->dataAdrs);            // 401fa8f0
        const std::int32_t index = static_cast<std::int32_t>((word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                             ::kernel::ps2mem::kBackRefIndexMask);  // 401fa8e8/ec
        record = base + index * stride;                                                  // 401fa8f8/fc
    }

    // 401fa904 `beq s0,zero` with `addiu v0,zero,1` in its ALWAYS-executed delay slot.
    if (record == 0) {
        return 1;
    }

    std::uint32_t entry = static_cast<std::uint32_t>(record);
    const SCRConditionDef* row = ps2ptr<const SCRConditionDef>(entry);

    const std::int32_t kind = row->listMode;  // 401fa90c
    // Each record's +8 word is a PS2 code address the binary calls with `jalr` (0x401FA95C / 0x401FA9D8),
    // routed through the rule-4(b) seam aomcc_scr_execConditionRecord (link/link_bridges.h).

    if (kind == 1) {  // 401fa910
        // ---- 0x401FA918..0x401FA980: EVERY record must return its expected value ----------
        if (row->conditionFunc == 0) {  // 401fa91c
            return 1;                   // 401faa00
        }
        for (;;) {
            const std::int32_t got = aomcc_scr_execConditionRecord(
                row->conditionFunc, ctx, row->intArg0, row->intArg1, row->intArg2, row->longArg0, row->longArg1,
                row->longArg2, entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell0)),
                entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell1)),
                entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell2)), row->floatArg0, row->floatArg1,
                row->floatArg2);               // 401fa95c
            if (row->expectedResult != got) {  // 401fa964/68
                return 0;                      // 401fa9f8/fc
            }
            entry += static_cast<std::uint32_t>(sizeof(SCRConditionDef));  // 401fa96c
            row = ps2ptr<const SCRConditionDef>(entry);
            if (row->conditionFunc == 0) {  // 401fa970/74
                return 1;                   // 401fa97c/80
            }
        }
    }

    if (kind == 2) {  // 401fa988
        // ---- 0x401FA990..0x401FA9FC: ANY record returning its expected value wins ---------
        if (row->conditionFunc == 0) {  // 401fa994 beql
            return 0;
        }
        for (;;) {
            const std::int32_t got = aomcc_scr_execConditionRecord(
                row->conditionFunc, ctx, row->intArg0, row->intArg1, row->intArg2, row->longArg0, row->longArg1,
                row->longArg2, entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell0)),
                entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell1)),
                entry + static_cast<std::uint32_t>(offsetof(SCRConditionDef, argCell2)), row->floatArg0, row->floatArg1,
                row->floatArg2);               // 401fa9d8
            if (row->expectedResult == got) {  // 401fa9e0/e4
                return 1;                      // 401faa00
            }
            entry += static_cast<std::uint32_t>(sizeof(SCRConditionDef));  // 401fa9e8
            row = ps2ptr<const SCRConditionDef>(entry);
            if (row->conditionFunc == 0) {  // 401fa9ec/f0
                return 0;                   // 401fa9f8/fc
            }
        }
    }

    // 401fa988 `bne a0,v1` with `daddu v0,zero,zero` in its always-executed delay slot.
    return 0;
}

}  // namespace gamecore
