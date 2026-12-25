#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"

namespace gamecore {
// Exact port of SCRFuncChangedColDamageOn (RETAIL GAMECORE 0x40219D30)
// UPGRADED: mods -- SCRFuncChangedColDamageOn is hookable
// UNRECOVERABLE: how many leading UNUSED parameter slots this function declares.  a0, a1, a2
// and t1 are each WRITTEN before they are ever read (0x40219D50, 0x40219D80, 0x40219DB0,
// 0x40219DCC), so the disassembly cannot distinguish "four unused
// arguments" from "no arguments in those slots" -- both compile to identical PS2 code.  CHOICE:
// declare only the three registers that are genuinely read (a3, t0, t2).  TIE-BREAKER: this
// is exactly what the byte-identical sibling SCRFuncCerberusChangedCol does (it declares only
// its t2 reference), and nothing in src/
// calls either symbol -- they are NICO-script entry points dispatched by the script VM, whose
// script data lives outside the module in NICO.DAT.
inline void SCRFuncChangedColDamageOn(uint64_t colAttrMask, uint64_t colAttrMatch, uint32_t* collisionRef) {
    AOM_MOD_HOOK(SCRFuncChangedColDamageOn, colAttrMask, colAttrMatch, collisionRef);
    // Inlined packed script-data reference decode.
    uint32_t encoded = *collisionRef;                                  // 40219d50  lw a0,0(t2)
    uint32_t offset = encoded & ::kernel::ps2mem::kBackRefOffsetMask;  // 40219d4c/54  ori + and
    uint32_t block = 0;                                                // 40219d68  daddu t2,zero,zero
    if (offset != 0) {                                                 // 40219d58  beq v0,zero
        block =
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(collisionRef) - offset);  // 40219d5c/64  subu + lw
    }

    uint32_t collClass = 0;                                                 // 40219da0  daddu a0,zero,zero
    if (block != 0 && block != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 40219d6c / 40219d78
        uint32_t index = (encoded >> ::kernel::ps2mem::kBackRefIndexShift) &
                         ::kernel::ps2mem::kBackRefIndexMask;  // 40219d7c/84  srl 18 + andi 0xfff
        uint32_t base = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))
                ->dataAdrs);  // 40219d88  lw a0,16(t2)
        uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))
                              ->type->recordSize;  // 40219d80/8c  lw a1,8(t2); lw v1,12(a1)
        collClass = base + index * stride;         // 40219d90/98  mult + addu
    }

    int resource = ::manager::GetCollisionResource(static_cast<int>(collClass));  // 40219da4
    ::manager::ChangeCollisionResourceAttribute(resource,                         // 40219dd4 tail call
                                                colAttrMask,                      // a1  <- 40219dac
                                                colAttrMatch,                     // a2  <- 40219db0
                                                8ull,                             // a3  <- 40219dc4
                                                0ull,                             // t0  <- 40219dc8
                                                8ull,                             // t1  <- 40219dcc
                                                8ull);                            // t2  <- 40219dd0
}

// Exact port of SCRFuncChangedColDamageOff (RETAIL GAMECORE 0x40219DE0)
// UPGRADED: mods -- SCRFuncChangedColDamageOff is hookable
// UNRECOVERABLE: the leading unused parameter slots -- identical case, identical choice and
// tie-breaker as documented on SCRFuncChangedColDamageOn above.
inline void SCRFuncChangedColDamageOff(uint64_t colAttrMask, uint64_t colAttrMatch, uint32_t* collisionRef) {
    AOM_MOD_HOOK(SCRFuncChangedColDamageOff, colAttrMask, colAttrMatch, collisionRef);
    // Inlined packed script-data reference decode.
    uint32_t encoded = *collisionRef;                                  // 40219e00  lw a0,0(t2)
    uint32_t offset = encoded & ::kernel::ps2mem::kBackRefOffsetMask;  // 40219dfc/04  ori + and
    uint32_t block = 0;                                                // 40219e18  daddu t2,zero,zero
    if (offset != 0) {                                                 // 40219e08  beq v0,zero
        block =
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(collisionRef) - offset);  // 40219e0c/14  subu + lw
    }

    uint32_t collClass = 0;                                                 // 40219e50  daddu a0,zero,zero
    if (block != 0 && block != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 40219e1c / 40219e28
        uint32_t index = (encoded >> ::kernel::ps2mem::kBackRefIndexShift) &
                         ::kernel::ps2mem::kBackRefIndexMask;  // 40219e2c/34  srl 18 + andi 0xfff
        uint32_t base = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))
                ->dataAdrs);  // 40219e38  lw a0,16(t2)
        uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))
                              ->type->recordSize;  // 40219e30/3c  lw a1,8(t2); lw v1,12(a1)
        collClass = base + index * stride;         // 40219e40/48  mult + addu
    }

    int resource = ::manager::GetCollisionResource(static_cast<int>(collClass));  // 40219e54
    ::manager::ChangeCollisionResourceAttribute(resource,                         // 40219e84 tail call
                                                colAttrMask,                      // a1  <- 40219e5c
                                                colAttrMatch,                     // a2  <- 40219e60
                                                8ull,                             // a3  <- 40219e74
                                                8ull,                             // t0  <- 40219e78
                                                8ull,                             // t1  <- 40219e7c
                                                0ull);                            // t2  <- 40219e80
}

}  // namespace gamecore
