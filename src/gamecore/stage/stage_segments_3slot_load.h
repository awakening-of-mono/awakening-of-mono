#pragma once
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "stage_layout_info_struct.h"

namespace gamecore {

// Exact port of loadStageSegments3Slot (RETAIL GAMECORE 0x40127D00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40124220 -- the chip record is 0x9C bytes
// UPGRADED: mods -- loadStageSegments3Slot is hookable
// One addStageSlotRefPacked thread (0x40129A00) per resolved entry of the cell's three +0x08 slots.
inline void loadStageSegments3Slot(uint32_t segment) {
    AOM_MOD_HOOK(loadStageSegments3Slot, segment);
    // Declare all registers once at function scope
    uint32_t t1, a1, layoutIndexField, a3, v1, a0, v0, a2, sp;
    uint32_t a1_val, a3_val;
    uint32_t refCursor, slotsLeft, s2, cellBits, streamGroup, s5, globalVar;
    uint32_t ra;
    uint32_t a4, a5, a6, a7, t2, t3;

    t1 = segment;

    a0 = segmentVariation();
    a2 = stageLayoutData();

    layoutIndexField = static_cast<int32_t>(t1) >> ::gamecore::kStageSegAreaShift;

    v1 = layoutIndexField & ::gamecore::kStageSegAreaMask;

    v0 = v1 << 2;

    v0 = v0 + v1;

    v0 = v0 << 3;

    a0 = a0 << 2;

    v0 = v0 - v1;

    v0 = v0 << 2;

    a2 = a2 + v0;

    a0 = a0 + a2;

    a0 = a0 + 8;

    a1 = 0x3FFFF;

    a2 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a0));

    v0 = a2 & a1;

    if (v0 == 0) {
        a0 = 0;
    } else {
        v0 = a0 - v0;
        a0 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
    }

    bool resolved = false;
    if (a0 != 0) {
        extern int32_t DldSysUndefSymbol;  // canonical: int32_t, not uint8_t[]
        v1 = DldSysUndefSymbol;

        if (a0 != v1) {
            v0 = a2 >> ::kernel::ps2mem::kBackRefIndexShift;

            a1 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a0))->type.addr;

            v0 = v0 & ::kernel::ps2mem::kBackRefIndexMask;

            a0 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a0))->dataAdrs;

            v1 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a1))->recordSize;

            v0 = v0 * v1;

            a2 = a0 + v0;
            resolved = true;
        }
    }

    if (!resolved)
        a2 = 0;

    // L_401242e4
    v1 = t1 << 27;

    a0 = layoutIndexField & ::gamecore::kStageSegAreaMask;

    v1 = static_cast<int32_t>(v1) >> 27;

    globalVar = cell::gamecore::gcGlobalVar;

    v0 = v1 << 4;

    cellBits = a0 << 5;

    v0 = v0 - v1;

    v0 = v0 << 2;

    s2 = (cell::kernel::DldSysUndefSymbol + 0x8000u) & 0xFFFF0000u;

    v0 = a2 + v0;

    uint32_t scriptObjBase =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::addStageSlotRefPacked);

    refCursor = v0 + 8;

    // 40124318: lui s4,0x0000 -- the HI16 of stageStreamGroup, completed by the LO16 before the call
    streamGroup = cell::gamecore::stageStreamGroup;

    slotsLeft = 2;

    do {
        v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(refCursor));

        v0 = 0x3FFFF;

        v0 = v1 & v0;

        if (v0 == 0) {
            a0 = 0;
        } else {
            v0 = refCursor - v0;
            a0 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        }

        bool resolvedSlot = false;
        if (a0 != 0) {
            v0 = DldSysUndefSymbol;

            if (a0 != v0) {
                v1 = v1 >> ::kernel::ps2mem::kBackRefIndexShift;

                a1 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a0))->type.addr;

                v1 = v1 & ::kernel::ps2mem::kBackRefIndexMask;

                a0 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a0))->dataAdrs;

                v0 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a1))->recordSize;

                v1 = v1 * v0;

                a0 = a0 + v1;
                resolvedSlot = true;
            }
        }

        if (!resolvedSlot)
            a0 = 0;

        // L_40124374
        if (a0 != 0) {
            v1 = DldSysUndefSymbol;

            v0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::g_stageDataBase));

            // 40124384: xor v1,v1,v0
            v1 = v1 ^ v0;

            if (v1 == 0) {
                v0 = 0;
            }

            if (v0 != 0) {
                a1 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            } else {
                a1 = 0;
            }

            v1 = a0 - a1;

            v0 = 0xCCCCCCCDu;

            v1 = static_cast<int32_t>(v1) >> 2;

            // 401243ac: mult v0,v1,v0 -- R5900 three-operand form (rd=v0), rd takes the LOW 32
            // bits. 0xCCCCCCCD is the inverse of 5 mod 2^32, so with the `sra 2` above this is
            // the exact division (a0 - a1) / 20.
            v0 = v1 * 0xCCCCCCCDu;
        } else {
            v0 = static_cast<uint32_t>(-1);
        }
        if (static_cast<int32_t>(v0) >= 0) {
            a1 = v0 << 15;

            a2 = reinterpret_cast<const ::gamecore::GcGlobalVar*>(static_cast<std::uintptr_t>(globalVar))->rootPtn;

            a1 = a1 | cellBits;

            a3 = 4096;

            a4 = 0;

            a5 = 1;

            a6 = 0;

            a7 = 0;

            v0 = createScriptObj(scriptObjBase, a1, a2, a3, a4, a5, a6, a7);

            a1 = streamGroup;

            a0 = v0;

            a2 = 0;

            a3 = 0;

            ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(a0), static_cast<int32_t>(a1),
                                                static_cast<int32_t>(a2), static_cast<int32_t>(a3));
        }

        slotsLeft = slotsLeft - 1;

        refCursor = refCursor + 4;
    } while (static_cast<int32_t>(slotsLeft) >= 0);

    // Function returns (epilogue at 0x40124400-0x40124424)
}

}  // namespace gamecore
