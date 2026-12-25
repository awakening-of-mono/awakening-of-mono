#pragma once
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "stage_layout_info_struct.h"

// Exact port of loadStageSegments2Slot (RETAIL GAMECORE 0x40127640)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123B60 -- the chip record is 0x9C bytes
// UPGRADED: mods -- loadStageSegments2Slot is hookable
//   Grid-based script object spawner. Takes grid index, computes cell offset,
//   looks up data structure, creates one script object via createScriptObj + isysAddGroupWithLinkParam.
//   56 of 56 instructions ported.
inline void loadStageSegments2Slot(uint32_t segment) {
    AOM_MOD_HOOK(loadStageSegments2Slot, segment);
    uint32_t v0, v1, layoutData, a2, a3, a4, a5, a6;
    uint64_t t0, t1, t2, t3, scriptObj;
    // slotsLeft is the loop counter and MUST be signed: 0x40123CA0 is `bgez`, a SIGNED test, and the
    // counter is meant to reach -1.  As uint32_t, `slotsLeft >= 0` is always true and the loop never ends.
    uint32_t refCursor, cellBits, streamGroup, slotCallback, globalVar;
    int32_t slotsLeft;

    a4 = segment >> ::gamecore::kStageSegAreaShift;

    a4 = a4 & ::gamecore::kStageSegAreaMask;

    // ((a4*5)*8 - a4)*4 = a4 * 0x9C
    v0 = a4 << 2;
    v0 = v0 + a4;
    v0 = v0 << 3;
    v0 = v0 - a4;
    v0 = v0 << 2;

    cellBits = a4 << 5;

    layoutData = stageLayoutData();

    // 0x40123b84/bbc: gcGlobalVar (sym_idx=449, symBase=0x40209000)
    globalVar = cell::gamecore::gcGlobalVar /* gcGlobalVar, XFF sym#449 sect=5 symBase=0x40209000 */;

    // 0x40123bb4/c70: sect=1 truetarget=0x40129a00
    slotCallback = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::addStageSlotRefPacked) /* sect 1 .text */;

    // 0x40123bac/c88: sect=11 addend=0x4b20 -> NOBITS 0x4020FA00+0x4b20=0x40214520
    streamGroup = cell::gamecore::stageStreamGroup /* GAMECORE NOBITS 0x4020FA00 + addend 0x4B20 */;

    refCursor = layoutData + v0;

    slotsLeft = 1;

    // Loop starts at 40123bc8; the binary repeats the load and resolve at the loop tail (a rotated
    // loop), written once here.
    do {
        // 40123bc8-40123be4: load and resolve pointer
        v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(refCursor));
        v0 = v1 & ::kernel::ps2mem::kBackRefOffsetMask;
        if (v0 != 0) {
            v0 = refCursor - v0;
            a4 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        } else {
            a4 = 0;
        }

        // 40123bec-40123c14: check validity and compute offset
        bool resolved = false;
        if (a4 != 0) {
            v0 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            if (a4 != v0) {
                v1 = v1 >> ::kernel::ps2mem::kBackRefIndexShift;
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->type.addr;
                v1 = v1 & ::kernel::ps2mem::kBackRefIndexMask;
                a4 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->dataAdrs;
                v0 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
                v1 = v1 * v0;
                a4 = a4 + v1;
                resolved = true;
            }
        }
        if (!resolved)
            a4 = 0;  // 40123c18

        // 40123c1c-40123c58: compute index or skip
        if (a4 != 0) {
            v1 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);

            v0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::g_stageDataBase));

            v1 = v1 ^ v0;
            v0 = (v1 == 0) ? 0 : v0;  // movz
            a5 = 0;
            if (v0 != 0) {
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            }

            v1 = a4 - a5;
            v1 = static_cast<int32_t>(v1) >> 2;

            // 40123C54 `mult v0,v1,v0` is the R5900 THREE-OPERAND form (rd=v0 != 0), so rd receives the
            // LOW 32 bits of the product and no mfhi/mflo follows. 0xCCCCCCCD is the inverse of 5 mod
            // 2^32, so together with the `sra 2` above this is the exact division (a4 - a5) / 20.
            v0 = v1 * 0xcccccccdu;
        } else {
            v0 = 0xffffffff;
        }
        // 40123c5c-40123c98: if v0 >= 0, create object
        if (!(static_cast<int32_t>(v0) < 0)) {
            a5 = v0 << 15;
            a6 = reinterpret_cast<const ::gamecore::GcGlobalVar*>(static_cast<std::uintptr_t>(globalVar))->rootPtn;
            a5 = a5 | cellBits;
            a3 = 0x1000;
            t0 = 0;
            t1 = 1;
            t2 = 0;

            scriptObj =
                ::gamecore::createScriptObj(static_cast<unsigned int>(slotCallback), static_cast<unsigned int>(a5),
                                            static_cast<unsigned int>(a6), 0x1000u, 0, 1, 0ULL, 0);

            // 40123c88-40123c94: prepare isysAddGroupWithLinkParam call
            a5 = streamGroup;
            a4 = static_cast<uint32_t>(scriptObj);
            a2 = 0;

            ::kernel::isysAddGroupWithLinkParam(a4, a5, 0, 0);
        }
        // 40123c9c-40123ca4: decrement counter and loop
        slotsLeft = slotsLeft - 1;
        // 40123CA4 `addiu s0,s0,4` is the DELAY SLOT of the bgez, so it runs on the not-taken
        // path too.
        refCursor = refCursor + 4;
    } while (slotsLeft >= 0);
}

// Exact port of unloadStageSegments2Slot (RETAIL GAMECORE 0x401277B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123CD0 -- the chip record is 0x9C bytes
// UPGRADED: mods -- unloadStageSegments2Slot is hookable
//   Grid-based script object spawner. Nearly identical to loadStageSegments2Slot, differs only
//   in the script object base address (0x40129b38 vs 0x40129a00).
//   56 of 56 instructions ported.
inline void unloadStageSegments2Slot(uint32_t segment) {
    AOM_MOD_HOOK(unloadStageSegments2Slot, segment);
    uint32_t v0, v1, layoutData, a2, a3, a4, a5, a6;
    uint64_t t0, t1, t2, t3, scriptObj;
    // slotsLeft is the loop counter and MUST be signed: 0x40123E10 is `bgez`, a SIGNED test, and the
    // counter is meant to reach -1.  As uint32_t, `slotsLeft >= 0` is always true and the loop never ends.
    uint32_t refCursor, cellBits, streamGroup, slotCallback, globalVar;
    int32_t slotsLeft;

    a4 = segment >> ::gamecore::kStageSegAreaShift;

    a4 = a4 & ::gamecore::kStageSegAreaMask;

    // ((a4*5)*8 - a4)*4 = a4 * 0x9C
    v0 = a4 << 2;
    v0 = v0 + a4;
    v0 = v0 << 3;
    v0 = v0 - a4;
    v0 = v0 << 2;

    cellBits = a4 << 5;

    layoutData = stageLayoutData();

    // 0x40123cf4/d2c: gcGlobalVar (sym_idx=449, symBase=0x40209000)
    globalVar = cell::gamecore::gcGlobalVar /* gcGlobalVar, XFF sym#449 sect=5 symBase=0x40209000 */;

    // 0x40123D0C HI16 + 0x40123D60/0x40123D90 LO16, same import, same shape as loadStageSegments2Slot.

    // 0x40123d24/de0: sect=1 truetarget=0x40129b38 (DIFFERENT from loadStageSegments2Slot)
    slotCallback = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::releaseStageSlotRefPacked) /* sect 1 .text */;

    // 0x40123d1c/df8: sect=11 addend=0x4b20
    streamGroup = cell::gamecore::stageStreamGroup /* GAMECORE NOBITS 0x4020FA00 + addend 0x4B20 */;

    refCursor = layoutData + v0;

    slotsLeft = 1;

    // Loop starts at 40123d38; the binary repeats the load and resolve at the loop tail (a rotated
    // loop), written once here.
    do {
        // 40123d38-40123d54: load and resolve pointer
        v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(refCursor));
        v0 = v1 & ::kernel::ps2mem::kBackRefOffsetMask;
        if (v0 != 0) {
            v0 = refCursor - v0;
            a4 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        } else {
            a4 = 0;
        }

        // 40123d5c-40123d84: check validity and compute offset
        bool resolved = false;
        if (a4 != 0) {
            v0 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            if (a4 != v0) {
                v1 = v1 >> ::kernel::ps2mem::kBackRefIndexShift;
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->type.addr;
                v1 = v1 & ::kernel::ps2mem::kBackRefIndexMask;
                a4 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->dataAdrs;
                v0 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
                v1 = v1 * v0;
                a4 = a4 + v1;
                resolved = true;
            }
        }
        if (!resolved)
            a4 = 0;  // 40123d88

        // 40123d8c-40123dc8: compute index or skip
        if (a4 != 0) {
            v1 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);

            v0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::g_stageDataBase));

            v1 = v1 ^ v0;
            v0 = (v1 == 0) ? 0 : v0;
            a5 = 0;
            if (v0 != 0) {
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            }

            v1 = a4 - a5;
            v1 = static_cast<int32_t>(v1) >> 2;

            // 40123DC4 `mult v0,v1,v0`: R5900 three-operand form, rd takes the LOW 32 bits.
            // 0xCCCCCCCD is the inverse of 5 mod 2^32, so with `sra 2` this is (a4 - a5) / 20.
            v0 = v1 * 0xcccccccdu;
        } else {
            v0 = 0xffffffff;
        }
        // 40123dcc-40123e08: if v0 >= 0, create object
        if (!(static_cast<int32_t>(v0) < 0)) {
            a5 = v0 << 15;
            a6 = reinterpret_cast<const ::gamecore::GcGlobalVar*>(static_cast<std::uintptr_t>(globalVar))->rootPtn;
            a5 = a5 | cellBits;
            a3 = 0x1000;
            t0 = 0;
            t1 = 1;
            t2 = 0;

            scriptObj =
                ::gamecore::createScriptObj(static_cast<unsigned int>(slotCallback), static_cast<unsigned int>(a5),
                                            static_cast<unsigned int>(a6), 0x1000u, 0, 1, 0ULL, 0);

            // 40123df8-40123e04: prepare isysAddGroupWithLinkParam call
            a5 = streamGroup;
            a4 = static_cast<uint32_t>(scriptObj);
            a2 = 0;

            ::kernel::isysAddGroupWithLinkParam(a4, a5, 0, 0);
        }
        // 40123e0c-40123e14: decrement counter and loop
        slotsLeft = slotsLeft - 1;
        // 40123E14 `addiu s0,s0,4` is the DELAY SLOT of the bgez.
        refCursor = refCursor + 4;
    } while (slotsLeft >= 0);
}
