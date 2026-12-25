#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include "../nico/nico_script_funcs_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of parseHydeObject (RETAIL GAMECORE 0x4011A508)
// UPGRADED: mods -- parseHydeObject is hookable
inline void parseHydeObject(void* p1, uint32_t records, int count, void* p4, int mode) {
    AOM_MOD_HOOK(parseHydeObject, p1, records, count, p4, mode);
    extern int DldSysUndefSymbol;

    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(p1));
    const uint32_t flag = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p4));  // s2

    ::manager::LayoutClass* const s0 = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4011a544 jal GetLayoutClass
    if (s0 == 0) {                                                       // 4011a550 beq s0,zero -> epilogue
        return;
    }

    // (2) record scan -------------------------------------------------------------------
    bool found = false;
    if (count != 0) {
        uint32_t rec = records;
        int32_t remaining = count - 1;
        for (;;) {
            const uint32_t node = rec;  // a2 BEFORE the increment
            const uint32_t word =
                *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(node));  // 4011a574/5e8
            const uint32_t backOffset = word & ::kernel::ps2mem::kBackRefOffsetMask;    // 4011a578 and v0,v1,t0
            rec += 8u;                                                                  // 4011a584 (plain delay slot)
            int32_t owner = 0;                                                          // 4011a590 daddu a0,zero,zero
            if (backOffset != 0) {                                                      // 4011a580 beq v0,zero
                owner =
                    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(node - backOffset));  // 4011a57c/8c
            }

            uint32_t resolved = 0;                           // 4011a598 / 4011a5c8
            if (owner != 0 && owner != DldSysUndefSymbol) {  // 4011a594 / 4011a59c/a0
                const int32_t descriptor = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))
                        ->type.addr);  // 4011a5a8
                const uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                       ::kernel::ps2mem::kBackRefIndexMask;  // 4011a5a4/ac
                const int32_t arrayBase = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))
                        ->dataAdrs);  // 4011a5b0
                const int32_t size = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(descriptor))
                        ->recordSize);                                                              // 4011a5b4
                resolved = static_cast<uint32_t>(arrayBase) + index * static_cast<uint32_t>(size);  // 4011a5b8/c0
            }

            if (resolved != 0) {  // 4011a5cc beql v0,zero
                const int32_t holder = *::kernel::ps2mem::ps2ptr<int32_t>(
                    static_cast<std::uint32_t>(resolved + 8u));  // 4011a5d4 lw v0,8(v0)
                if (holder == obj) {                             // 4011a5d8 beq v0,s1
                    found = true;                                // 4011a5dc addiu v0,zero,1
                    break;
                }
            }
            --remaining;            // 4011a5d0 or 4011a5e0
            if (remaining == -1) {  // 4011a5e4 bnel a3,t1
                found = false;      // 4011a5ec
                break;
            }
        }
    }

    // (3) flag rewrite ------------------------------------------------------------------
    if (found) {
        const int32_t cls = static_cast<int32_t>(s0->dispBlock.addr);
        if (cls != 0) {
            if (mode == 7) {
                uint64_t* const w =
                    &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(cls))->dispFlags;
                *w = (*w & ~static_cast<uint64_t>(::manager::kDispModelHidden)) |
                     (static_cast<uint64_t>(flag & 1u) << 4);                       // 4011a60c..24
                const int32_t gate = static_cast<int32_t>(s0->clothDefs.addr);      // 4011a628
                if (gate != 0) {                                                    // 4011a62c beq v1,zero
                    const int32_t cls2 = static_cast<int32_t>(s0->dispBlock.addr);  // 4011a634
                    const uint64_t g = ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(cls2))
                                           ->dispFlags;  // 4011a638
                    if ((g & ::manager::kDispModelHidden) != 0 || (g & ::manager::kDispModelHideCloth) == 0) {
                        const int32_t work = static_cast<int32_t>(s0->clothWork.addr);  // 4011a64c/58
                        ::manager::SetClothAccessSwitch_SystemSetting(
                            static_cast<uint32_t>(work),
                            static_cast<char>(flag == 0u ? 1 : 0));  // 4011a65c/60
                    }
                }
            } else {
                // 4011a670..4011a75c: bits 0..2 of `mode` select bit 5, bit 7, bit 6.
                const uint64_t bit5 = static_cast<uint64_t>(flag & 1u) << 5;  // 4011a678 dsll s6
                const uint64_t bit6 = static_cast<uint64_t>(flag & 1u) << 6;  // 4011a674 dsll s7
                const uint64_t bit7 = static_cast<uint64_t>(flag & 1u) << 7;  // 4011a67c dsll s5
                for (int sel = 0; sel < 3; ++sel) {                           // 4011a670 / 4011a74c / 4011a750/54
                    if (((static_cast<uint32_t>(mode) >> sel) & 1u) == 0) {   // 4011a680/88/8c
                        continue;
                    }
                    if (sel == 0) {                                                                 // 4011a6a4 beql
                        uint64_t* const c = &s0->dispBlock->dispFlags;                              // 4011a6a8
                        *c = (*c & ~static_cast<uint64_t>(::manager::kDispModelHideModel)) | bit5;  // 4011a6c8..d8/748
                    } else if (sel == 1) {                                            // 4011a694 beq s1,v0
                        const int32_t c1 = static_cast<int32_t>(s0->dispBlock.addr);  // 4011a6e0
                        uint64_t* const w1 =
                            &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(c1))->dispFlags;
                        *w1 = (*w1 & ~static_cast<uint64_t>(::manager::kDispModelHideCloth)) | bit7;  // 4011a6e4..f4
                        const int32_t gate = static_cast<int32_t>(s0->clothDefs.addr);                // 4011a6f8
                        if (gate == 0) {                                                              // 4011a6fc beql
                            continue;
                        }
                        const int32_t c2 = static_cast<int32_t>(s0->dispBlock.addr);  // 4011a704
                        const uint64_t g =
                            ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(c2))
                                ->dispFlags;  // 4011a708
                        if ((g & ::manager::kDispModelHideCloth) == 0 && (g & ::manager::kDispModelHidden) != 0) {
                            continue;
                        }
                        const int32_t work = static_cast<int32_t>(s0->clothWork.addr);  // 4011a714/24
                        ::manager::SetClothAccessSwitch_SystemSetting(
                            static_cast<uint32_t>(work),
                            static_cast<char>(flag == 0u ? 1 : 0));                   // 4011a728/2c
                    } else {                                                          // 4011a6b8 beql s1,a0(=2)
                        const int32_t c2 = static_cast<int32_t>(s0->dispBlock.addr);  // 4011a6bc
                        uint64_t* const w2 =
                            &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(c2))->dispFlags;
                        *w2 = (*w2 & ~static_cast<uint64_t>(::manager::kDispModelHideShadow)) | bit6;  // 4011a738..48
                    }
                }
            }
        }
    }

    // (4) child link-tree walk ----------------------------------------------------------
    int link = ::manager::GetTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(s0->childLinks)));  // 4011a5f4 a0 = s0+0x10C; 4011a78c
    while (link != 0) {                                                      // 4011a794/98
        const int child = ::manager::GetTwoWayLinkData(link);                // 4011a768/6c
        parseHydeObject(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(child))), records, count,
                        p4, mode);                  // 4011a770..84
        link = ::manager::GetTwoWayLinkNext(link);  // 4011a788/8c
    }
}

// Exact port of nico_hydePlayerByMagireManteau (RETAIL GAMECORE 0x40179E28)
// UPGRADED: mods -- nico_hydePlayerByMagireManteau is hookable
void nico_hydePlayerByMagireManteau(void* playerObj,
                                    void* hide) {  // strong: st_opflow_emit_wire.cpp calls it from another TU
    AOM_MOD_HOOK(nico_hydePlayerByMagireManteau, playerObj, hide);
    const uint32_t list = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListPlayerHydeList");
    const int count = static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count);
    if (count != 0) {
        parseHydeObject(playerObj, ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs, count, hide, 3);
    }
}

// Exact port of nico_hydePlayerByNearClip (RETAIL GAMECORE 0x40179E70)
// UPGRADED: mods -- nico_hydePlayerByNearClip is hookable
inline int32_t nico_hydePlayerByNearClip(void* playerObj, void* hide) {
    AOM_MOD_HOOK(nico_hydePlayerByNearClip, playerObj, hide);
    const uint32_t list = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListPlayerHydeList");
    const int count = static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count);
    if (count != 0) {
        parseHydeObject(playerObj, ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs, count, hide, 7);
    }
    return 0;
}
}  // namespace gamecore
