#pragma once

#include "seamless_layout_struct.h"
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "stage_layout_info_struct.h"

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE

// Exact port of unloadStageSegments3Slot (RETAIL GAMECORE 0x40127F08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40124428 -- the chip record is 0x9C bytes
// UPGRADED: mods -- unloadStageSegments3Slot is hookable
// One releaseStageSlotRefPacked thread (0x40129B38) per resolved entry of the cell's three +0x08 slots.
inline void unloadStageSegments3Slot(uint32_t segment) {
    AOM_MOD_HOOK(unloadStageSegments3Slot, segment);
    std::int32_t load_ok;
    unsigned long long v0_obj;
    uint32_t v1_check;
    uint32_t v1_mult;
    // Declared once at function scope: `a5` was declared three times in one scope
    // (C2086/C2374). Declarations only -- no logic moved.
    v0_obj = 0;
    uint32_t a5 = 0, a5_param = 0, a6_loadState = 0;

    uint32_t t1 = segment;
    uint32_t layoutIndexField = t1 >> ::gamecore::kStageSegAreaShift;
    uint32_t v1 = layoutIndexField & ::gamecore::kStageSegAreaMask;

    uint32_t a4_ptr1 = segmentVariation();
    uint32_t a6_ptr2 = stageLayoutData();

    uint32_t v0 = (v1 << 2) + v1;  // v1 * 5
    v0 = v0 << 3;
    a4_ptr1 = a4_ptr1 << 2;
    v0 = (v0 - v1) << 2;  // (v1*40 - v1) * 4 = v1 * 0x9C
    a6_ptr2 = a6_ptr2 + v0;
    a4_ptr1 = a4_ptr1 + a6_ptr2 + 8;

    uint32_t a6 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a4_ptr1));
    v0 = a6 & ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t a4_resolved = 0;
    if (v0 != 0) {
        v0 = a4_ptr1 - v0;
        a4_resolved = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
    }

    if (a4_resolved != 0) {
        if (a4_resolved != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
            v0 = (a6 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            a5 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                     ->type.addr;
            a4_resolved = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                              ->dataAdrs;
            v1 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(a5))->recordSize;
            a6 = a4_resolved + (v0 * v1);
        } else {
            a6 = 0;
        }
    } else {
        a6 = 0;
    }
    v1 = (t1 << 27) >> 27;
    uint32_t a4 = layoutIndexField & ::gamecore::kStageSegAreaMask;
    v0 = (v1 << 4) - v1;  // v1 * 15

    // Reloc sym_idx=449 name='gcGlobalVar' symBase=0x40209000

    v0 = v0 << 2;
    uint32_t packedLayoutBits = a4 << 5;

    v0 = a6 + v0;
    uint32_t releaseSlotRefFn =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::releaseStageSlotRefPacked);

    uint32_t slotRefPtr = v0 + 8;
    // Reloc sect=11 addend=0x4b20 → GAMECORE NOBITS base 0x4020FA00 + 0x4b20 = 0x40214520
    uint32_t streamGroup = cell::gamecore::stageStreamGroup;

    int32_t slotsLeft = 2;

    while (true) {  // L_40124528 loop
        v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotRefPtr));
        v0 = v1 & ::kernel::ps2mem::kBackRefOffsetMask;
        a4 = 0;
        if (v0 != 0) {
            v0 = slotRefPtr - v0;
            a4 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        }

        if (a4 != 0) {
            // Reloc sym_idx=3465 name='DldSysUndefSymbol', true cell 0x40032F84
            v0 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            if (a4 != v0) {
                v1 = (v1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                a5 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4))->type.addr;
                a4 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4))->dataAdrs;
                v0 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(a5))->recordSize;
                a4 = a4 + (v1 * v0);
            } else {
                a4 = 0;
            }
        } else {
            a4 = 0;
        }
        if (a4 != 0) {
            // Reloc sym_idx=3513 name='SH_StageDataDEFAULT' sect=0 (runtime-linked import)
            // Resolved at runtime to g_stageDataBase
            v1 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));
            v1 = v1 ^ v0;
            v0 = (v1 == 0) ? 0 : v0;  // movz
            a5 = 0;
            if (v0 != 0) {
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            }
            // 401245A8 is `sra` (arithmetic), and 401245B4 `mult v0,v1,v0` is the R5900
            // three-operand form, rd taking the LOW 32 bits. 0xCCCCCCCD is the inverse of 5
            // mod 2^32, so the pair is the exact division (a4 - a5) / 20.
            v1 = static_cast<uint32_t>(static_cast<int32_t>(a4 - a5) >> 2);
            v0 = v1 * 0xcccccccdu;
        } else {
            v0 = 0xffffffff;
        }
        // L_401245bc
        if (!(static_cast<int32_t>(v0) < 0)) {
            a5_param = (v0 << 15) | packedLayoutBits;
            a6_loadState = gcGlobal()->rootPtn;

            v0_obj = ::gamecore::createScriptObj(static_cast<unsigned int>(releaseSlotRefFn),
                                                 static_cast<unsigned int>(a5_param),
                                                 static_cast<unsigned int>(a6_loadState), 0x1000u, 0, 1, 0ULL, 0);

            // Call ::kernel::isysAddGroupWithLinkParam(obj, sect11_data, 0, 0)
            ::kernel::isysAddGroupWithLinkParam(static_cast<uint32_t>(v0_obj), streamGroup, 0, 0);
        }
        slotsLeft = slotsLeft - 1;
        if (slotsLeft >= 0) {
            slotRefPtr = slotRefPtr + 4;
            continue;  // Loop back to L_40124528
        }
        break;
    }
}

// Exact port of loadStageSegments4Slot (RETAIL GAMECORE 0x401271D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401236F0 -- the chip record is 0x9C bytes
// UPGRADED: mods -- loadStageSegments4Slot is hookable
//   Grid cell object spawner variant. Takes cell index, loops 3 times (s2=3),
//   checks load segments and spawns script objects at offset +20.
//   93 of 93 instructions ported.
inline void loadStageSegments4Slot(uint32_t segment) {
    AOM_MOD_HOOK(loadStageSegments4Slot, segment);
    bool load_ok;
    unsigned long long v0_obj;
    uint32_t v1_check;
    uint32_t v1_mult;
    uint32_t recordIndex, slotPtr, slotsLeft, s3, packedLayoutBits, streamGroup, addSlotRefFn, gcGlobals;
    uint32_t t1, layoutIndexField, v1, v0, a4, a5, a6;

    t1 = segment;
    layoutIndexField = t1 >> ::gamecore::kStageSegAreaShift;
    v1 = layoutIndexField & ::gamecore::kStageSegAreaMask;

    a4 = segmentVariation();
    a6 = stageLayoutData();

    v0 = (v1 << 2) + v1;  // v1 * 5
    v0 = v0 << 3;
    a4 = a4 << 2;
    v0 = (v0 - v1) << 2;  // (v1*40 - v1) * 4 = v1 * 0x9C

    a6 = a6 + v0;
    a4 = a4 + a6 + 8;

    a5 = ::kernel::ps2mem::kBackRefOffsetMask;
    a6 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a4));
    v0 = a6 & a5;
    uint32_t a4_resolved = 0;
    if (v0 != 0) {
        v0 = a4 - v0;
        a4_resolved = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
    }

    if (a4_resolved != 0) {
        v1_check = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol); /* DldSysUndefSymbol sentinel VALUE */
        if (a4_resolved == v1_check) {
            a6 = 0;
        } else {
            v0 = (a6 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            a5 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                     ->type.addr;
            a4_resolved = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                              ->dataAdrs;
            v1_mult = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
            a6 = a4_resolved + (v0 * v1_mult);
        }
    } else {
        a6 = 0;
    }
    v1 = (t1 << 27) >> 27;
    a4 = layoutIndexField & ::gamecore::kStageSegAreaMask;
    v0 = (v1 << 4) - v1;  // v1 * 15

    // Reloc sym_idx=449 name='gcGlobalVar' symBase=0x40209000
    gcGlobals = cell::gamecore::gcGlobalVar;

    v0 = v0 << 2;
    packedLayoutBits = a4 << 5;

    v0 = a6 + v0;
    // Reloc HI16@0x401237e0 addend=0x30000, LO16@0x401238c8 addend=0xFFFF9A00
    // Manual calc: 0x40100000 + 0x30000 + sign_extend(0x9A00) = 0x40129A00
    // (tool's "truetarget=0x400f9a00" is WRONG — it didn't pair the HI16)
    addSlotRefFn = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::addStageSlotRefPacked);

    slotPtr = v0 + 20;  // offset +20
    // Reloc sect=11 addend=0x4b20 → GAMECORE NOBITS 0x4020FA00+0x4b20=0x40214520
    streamGroup = cell::gamecore::stageStreamGroup;

    slotsLeft = 3;  // loop 3 times

    while (true) {  // L_401237f0
        uint32_t v1_word = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotPtr));
        v0 = v1_word & ::kernel::ps2mem::kBackRefOffsetMask;
        a4 = 0;
        if (v0 != 0) {
            v0 = slotPtr - v0;
            a4 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        }

        if (a4 != 0) {
            // Reloc sym_idx=3465 name='DldSysUndefSymbol', true cell 0x40032F84
            v0 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            if (a4 != v0) {
                v1 = (v1_word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->type.addr;
                a4 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->dataAdrs;
                v0 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
                a4 = a4 + (v1 * v0);
            } else {
                a4 = 0;
            }
        } else {
            a4 = 0;
        }
        if (a4 != 0) {
            // Reloc sym_idx=3513 name='SH_StageDataDEFAULT' sect=0 (runtime-linked import)
            v1 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));
            v1 = v1 ^ v0;
            v0 = (v1 == 0) ? 0 : v0;  // movz
            a5 = 0;
            if (v0 != 0) {
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            }
            // 40123870 is `sra` (arithmetic), and 4012387C `mult s0,v1,v0` is the R5900
            // three-operand form (rd=s0), rd taking the LOW 32 bits. 0xCCCCCCCD is the inverse
            // of 5 mod 2^32, so the pair is the exact division (a4 - a5) / 20.
            v1 = static_cast<uint32_t>(static_cast<int32_t>(a4 - a5) >> 2);
            recordIndex = v1 * 0xcccccccdu;
        } else {
            recordIndex = 0xffffffff;
        }
        v0 = reinterpret_cast<const ::gamecore::SeamlessLayoutStageSlot*>(static_cast<std::uintptr_t>(slotPtr))->flags;
        v1 = 0xfffffffe;
        v0 = v0 & v1;
        reinterpret_cast<::gamecore::SeamlessLayoutStageSlot*>(static_cast<std::uintptr_t>(slotPtr))->flags = v0;

        if (!(static_cast<int32_t>(recordIndex) < 0)) {
            // backStageCheckLoadSeg returns long (0 or 1)
            load_ok = ::gamecore::backStageCheckLoadSeg(
                ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotPtr)));
            if (load_ok) {
                a5 = (recordIndex << 15) | packedLayoutBits;
                a6 = reinterpret_cast<const ::gamecore::GcGlobalVar*>(static_cast<std::uintptr_t>(gcGlobals))->rootPtn;

                v0_obj =
                    ::gamecore::createScriptObj(static_cast<unsigned int>(addSlotRefFn), static_cast<unsigned int>(a5),
                                                static_cast<unsigned int>(a6), 0x1000u, 0, 1, 0ULL, 0);

                ::kernel::isysAddGroupWithLinkParam(static_cast<uint32_t>(v0_obj), streamGroup, 0, 0);

                v1 = reinterpret_cast<const ::gamecore::SeamlessLayoutStageSlot*>(static_cast<std::uintptr_t>(slotPtr))
                         ->flags;
                v1 = v1 | 1;
                reinterpret_cast<::gamecore::SeamlessLayoutStageSlot*>(static_cast<std::uintptr_t>(slotPtr))->flags =
                    v1;
            }
        }
        slotsLeft = slotsLeft - 1;
        if (static_cast<int32_t>(slotsLeft) >= 0) {  // bgez: signed
            slotPtr = slotPtr + 8;
            continue;
        }
        break;
    }
}

// Exact port of unloadStageSegments (RETAIL GAMECORE 0x40127408)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123928 -- the chip record is 0x9C bytes
// UPGRADED: mods -- unloadStageSegments is hookable
//   Grid cell object spawner variant. Takes cell index, loops 3 times (s2=3),
//   checks if bit 0 is set before spawning at offset +16/+20.
//   149 of 149 instructions ported.
inline void unloadStageSegments(uint32_t segment) {
    AOM_MOD_HOOK(unloadStageSegments, segment);
    std::int32_t load_ok;
    unsigned long long v0_obj;
    uint32_t v1_check;
    uint32_t v1_mult;
    uint32_t s0, slotPtr, slotsLeft, s3, packedLayoutBits, streamGroup, releaseSlotRefFn, gcGlobals;
    uint32_t t1, layoutIndexField, v1, v0, a4, a5, a6;

    t1 = segment;
    layoutIndexField = t1 >> ::gamecore::kStageSegAreaShift;
    v1 = layoutIndexField & ::gamecore::kStageSegAreaMask;

    a4 = segmentVariation();
    a6 = stageLayoutData();

    v0 = (v1 << 2) + v1;  // v1 * 5
    v0 = v0 << 3;
    a4 = a4 << 2;
    v0 = (v0 - v1) << 2;  // (v1*40 - v1) * 4 = v1 * 0x9C

    a6 = a6 + v0;
    a4 = a4 + a6 + 8;

    a5 = ::kernel::ps2mem::kBackRefOffsetMask;
    a6 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a4));
    v0 = a6 & a5;
    uint32_t a4_resolved = 0;
    if (v0 != 0) {
        v0 = a4 - v0;
        a4_resolved = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
    }

    if (a4_resolved != 0) {
        v1_check = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol); /* DldSysUndefSymbol sentinel VALUE */
        if (a4_resolved == v1_check) {
            a6 = 0;
        } else {
            v0 = (a6 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            a5 = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                     ->type.addr;
            a4_resolved = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(a4_resolved))
                              ->dataAdrs;
            v1_mult = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
            a6 = a4_resolved + (v0 * v1_mult);
        }
    } else {
        a6 = 0;
    }
    v1 = (t1 << 27) >> 27;
    a4 = layoutIndexField & ::gamecore::kStageSegAreaMask;
    v0 = (v1 << 4) - v1;  // v1 * 15

    // Reloc sym_idx=449 name='gcGlobalVar' symBase=0x40209000
    gcGlobals = cell::gamecore::gcGlobalVar;

    v0 = v0 << 2;
    packedLayoutBits = a4 << 5;

    v0 = a6 + v0;
    // Reloc HI16@0x40123a18 addend=0x30000, LO16@0x40123ae4 addend=0xFFFF9B38
    // Manual calc: 0x40100000 + 0x30000 + sign_extend(0x9B38) = 0x40129B38
    // (tool's "truetarget=0x400f9b38" is WRONG — it didn't pair the HI16)
    releaseSlotRefFn =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::releaseStageSlotRefPacked);

    slotPtr = v0 + 20;
    s0 = v0 + 16;
    // Reloc sect=11 addend=0x4b20 → GAMECORE NOBITS 0x4020FA00+0x4b20=0x40214520
    streamGroup = cell::gamecore::stageStreamGroup;

    slotsLeft = 3;  // loop 3 times

    while (true) {  // L_40123a30
        uint32_t v1_word =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::SeamlessLayoutStageSlot>(static_cast<std::uint32_t>(slotPtr))
                ->stageRef.word;
        v0 = v1_word & ::kernel::ps2mem::kBackRefOffsetMask;
        a4 = 0;
        if (v0 != 0) {
            v0 = slotPtr - v0;
            a4 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
        }

        if (a4 != 0) {
            // Reloc sym_idx=3465 name='DldSysUndefSymbol', true cell 0x40032F84
            v0 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            if (a4 != v0) {
                v1 = (v1_word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->type.addr;
                a4 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(a4))->dataAdrs;
                v0 = reinterpret_cast<const ::kernel::SheetType*>(static_cast<std::uintptr_t>(a5))->recordSize;
                a4 = a4 + (v1 * v0);
            } else {
                a4 = 0;
            }
        } else {
            a4 = 0;
        }
        if (a4 != 0) {
            // Reloc sym_idx=3513 name='SH_StageDataDEFAULT' sect=0 (runtime-linked import)
            v1 = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
            v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));
            v1 = v1 ^ v0;
            v0 = (v1 == 0) ? 0 : v0;  // movz
            a5 = 0;
            if (v0 != 0) {
                a5 = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(v0))->dataAdrs;
            }
            // 40123AB0 is `sra` (arithmetic), and 40123ABC `mult v1,v1,v0` is the R5900
            // three-operand form (rd=v1), rd taking the LOW 32 bits -- exact division by 20.
            v1 = static_cast<uint32_t>(static_cast<int32_t>(a4 - a5) >> 2);
            v1 = v1 * 0xcccccccdu;
        } else {
            v1 = 0xffffffff;
        }
        // L_40123ac4
        if (!(static_cast<int32_t>(v1) < 0)) {
            v0 =
                ::kernel::ps2mem::ps2ptr<const ::gamecore::SeamlessLayoutStageSlot>(static_cast<std::uint32_t>(slotPtr))
                    ->flags;
            v0 = v0 & 1;
            if (v0 != 0) {
                a5 = (v1 << 15) | packedLayoutBits;
                a6 = reinterpret_cast<const ::gamecore::GcGlobalVar*>(static_cast<std::uintptr_t>(gcGlobals))->rootPtn;

                v0_obj = ::gamecore::createScriptObj(static_cast<unsigned int>(releaseSlotRefFn),
                                                     static_cast<unsigned int>(a5), static_cast<unsigned int>(a6),
                                                     0x1000u, 0, 1, 0ULL, 0);

                ::kernel::isysAddGroupWithLinkParam(static_cast<uint32_t>(v0_obj), streamGroup, 0, 0);
            }
        }
        v0 = ::kernel::ps2mem::ps2ptr<const ::gamecore::SeamlessLayoutStageSlot>(static_cast<std::uint32_t>(slotPtr))
                 ->flags;
        v1 = 0xfffffffe;
        slotsLeft = slotsLeft - 1;
        v0 = v0 & v1;
        ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessLayoutStageSlot>(static_cast<std::uint32_t>(slotPtr))->flags = v0;
        slotPtr = slotPtr + 8;

        if (static_cast<int32_t>(slotsLeft) >= 0) {  // bgez: signed
            s0 = s0 + 8;
            continue;
        }
        break;
    }
}
