#pragma once
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// *(DldSysUndefSymbol) -- the KERNEL marker word, host storage in link_globals.cpp.
extern int DldSysUndefSymbol;

// &SH_StageDataDEFAULT -- the GAMECORE runtime-linked import (XFF sym_idx=3513, sym.sect=0).
// Same host stand-in link/bridges/gamecore_to_manager.h uses for the identical guard on &SH_BossStatusDEFAULT.
extern uint32_t* g_stageDataBase;

// createScriptObj (MANAGER 0x4027FEE8), named by the R_MIPS_26 at 0x40123FE0:
// sym_idx=1610 name='createScriptObj' sym.addr=0x0007fee8 sym.sect=0.
std::int64_t createScriptObj(unsigned int base, unsigned int p1, unsigned int type, unsigned int flags, int priority,
                             int p5, std::uint64_t parent, int p7);

// Exact port of loadStageSegments1Slot (RETAIL GAMECORE 0x40127920)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123E40 -- the chip record is 0x9C bytes
// 123 instructions, [0x40123E40, 0x40124028]; one of the two per-segment spawn callbacks
// stageSegmentStreamTask takes the address of.
// UPGRADED: mods -- loadStageSegments1Slot is hookable
inline void loadStageSegments1Slot(int32_t inputCoord) {
    AOM_MOD_HOOK(loadStageSegments1Slot, inputCoord);
    // 40123E48/40123E50
    const int32_t gridY = (inputCoord >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;

    // 40123E54 / 40123E5C: LO16 against sect=5 symBase=0x40208DF0, truetargets below.
    const uint32_t colBase = segmentVariation();
    const uint32_t rowBase = stageLayoutData();

    uint32_t cell = (colBase << 2) + (rowBase + static_cast<uint32_t>(gridY) * 0x9Cu) + 8u;

    // 40123EA8-40123EF0: resolve the packed self-relative back-reference stored in the cell.
    const uint32_t word = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell));
    const uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t owner =
        (back == 0u) ? 0u : *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell - back));

    uint32_t entity = 0u;
    if (owner != 0u && owner != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t idx = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        const uint32_t table =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))->type.addr;
        const uint32_t base =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))->dataAdrs;
        const uint32_t stride =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(table))->recordSize;
        // 40123EE8 `mult v0,v0,v1`: R5900 three-operand form, rd takes the LOW 32 bits.
        entity = base + idx * stride;
    }

    // 40123EFC/40123F04 are `sll 27` then `sra 27`, so this field is SIGN-EXTENDED from bit 4
    // and runs -16..+15 -- it is not `inputCoord & 0x1f`.
    const int32_t lane = static_cast<int32_t>(static_cast<uint32_t>(inputCoord) << 27) >> 27;

    // 40123F0C-40123F2C: ((lane<<4) - lane) << 2 == lane * 0x3c, then +0x34.
    uint32_t slot = entity + static_cast<uint32_t>(lane * 0x3c) + 0x34u;

    // 40123F28 seeds the counter at 0 and 40123FFC/40124000 decrement-then-`bgez`, so the
    // body runs exactly once; the `addiu s0,s0,4` at 40124004 is the branch delay slot.
    int32_t counter = 0;
    do {
        // 40123F30-40123F7C: the same back-reference resolve, one level down.
        const uint32_t fieldWord = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slot));
        const uint32_t fieldBack = fieldWord & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t fieldOwner =
            (fieldBack == 0u) ? 0u : *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slot - fieldBack));

        uint32_t record = 0u;
        if (fieldOwner != 0u && fieldOwner != static_cast<uint32_t>(DldSysUndefSymbol)) {
            const uint32_t idx2 =
                (fieldWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const uint32_t table2 =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(fieldOwner))
                    ->type.addr;
            const uint32_t base2 =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(fieldOwner))->dataAdrs;
            const uint32_t stride2 =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(table2))->recordSize;
            record = base2 + idx2 * stride2;
        }

        int32_t calcIdx = -1;  // 40123FC0
        if (record != 0u) {    // 40123F84
            // 40123F8C/40123F90 are a HI16/LO16 pair relocated against the runtime-linked
            // import SH_StageDataDEFAULT (sym_idx=3513, sym.sect=0). Unapplied they read as a
            // literal 0, which is what makes them look like a sentinel test.
            const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));
            // 40123F94/40123F98 `xor` + `movz`: the base collapses to 0 while the import is
            // still the DldSysUndefSymbol marker.
            const uint32_t stageBase = (static_cast<uint32_t>(DldSysUndefSymbol) != importBase) ? importBase : 0u;
            uint32_t tableBase = 0u;  // 40123FA0 (delay slot)
            if (stageBase != 0u) {
                tableBase = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(stageBase))
                                ->dataAdrs;
            }
            const int32_t wordOfs = static_cast<int32_t>(record - tableBase) >> 2;
            calcIdx = static_cast<int32_t>(static_cast<uint32_t>(wordOfs) * 0xcccccccdu);
        }

        if (calcIdx >= 0) {  // 40123FC4 `bltz a1`
            // 40123FC8: LO16 sect=1, truetarget 0x40129820.
            // 40123FCC: gcGlobalVar (sym_idx=449, symBase=0x40209000) + 0x304.
            const int32_t scriptArg = *reinterpret_cast<int32_t*>(&gcGlobal()->rootPtn);

            // 40123FC8..40123FE4: a0=0x40129820, a1=calcIdx (left in place by the mult),
            // a2=*(0x40209304), a3=0x1000, t0=0, t1=1, t2=0, t3=0.
            const int64_t threadObj = ::gamecore::createScriptObj(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::addStageSlotRefByIndex),
                static_cast<unsigned int>(calcIdx), static_cast<unsigned int>(scriptArg), 0x1000u, 0, 1, 0ULL,
                0);  // 40123FE0

            // 40123FE8: HI16/LO16 sym_idx=4 sym.sect=11 (NOBITS) addend 0x4B20, so
            // GAMECORE .bss 0x4020FA00 + 0x4B20 -- the isys group stageSegmentStreamTask walks.
            ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(threadObj),
                                                static_cast<int>(cell::gamecore::stageStreamGroup), 0,
                                                0);  // 40123FF4
        }

        counter -= 1;  // 40123FFC
        slot += 4u;    // 40124004 (delay slot)
    } while (counter >= 0);  // 40124000
}

}  // namespace gamecore
