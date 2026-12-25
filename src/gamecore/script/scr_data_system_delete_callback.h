#pragma once
#include "scr_base_func_def_struct.h"
#include <cstdint>
#include "scr_data_ctrl_work_struct.h"

// rule 4(b) seam for the SCR base-func record word; defined in link/link_bridges.h.
extern "C" inline void aomcc_scr_execBaseFuncRecord(std::uint32_t ps2CodeWord, void* ctx, std::int32_t a1,
                                                    std::int32_t a2, std::int64_t a3, std::int64_t t0, std::uint32_t t1,
                                                    std::uint32_t t2, std::uint32_t t3, std::uint32_t sp0, float f12,
                                                    float f13, float f14, float f15);

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline void deleteUserPathWork(int pathWorkAddr);
inline void deleteGazeCtrlWork(int gazeCtrlWork);
inline std::uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const std::uint32_t* strPtr);
inline void stagemanager_unloadstageByStrptr(const std::uint32_t* stageStrPtr);

// Exact port of scrDataSystemDeleteCallBack (RETAIL GAMECORE 0x4021CA78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FAA18 -- script control work offsets
// UPGRADED: mods -- scrDataSystemDeleteCallBack is hookable
// UNRECOVERABLE: the interleaving of the four FLOAT arguments among the nine integer ones in
//   the record's call signature.  PS2 EABI draws GPR and FP argument registers from INDEPENDENT
//   pools, so any ordering that keeps a0-a3/t0-t3 in register order, the ninth on the stack,
//   and f12-f15 in register order compiles to byte-identical PS2 code.  CHOICE, with its
//   tie-breaker: integers first in register order, then the single stack slot, then the floats.
//   That is the SAME tie-breaker exec_condition.h:118-127 chose for the very similar condition
//   record, so the two agree; and the stack slot must follow the eighth GPR for an EABI
//   compiler to spill it there, which putting the floats last keeps visible.
//
// BRANCH KINDS.  Exactly ONE branch in this body is LIKELY: 0x401FAAA8 `beql s0,zero`, whose
// delay slot `lw v1,16716(s2)` therefore runs only when the record list is EMPTY -- and the
// fall-through path performs the identical load at 0x401FAB0C, so both paths reach the second
// phase with the same v1.  Every other branch (0x401FAA54, 0x401FAA5C, 0x401FAA6C, 0x401FAA78,
// 0x401FAA94, 0x401FAAB4, 0x401FAB04, 0x401FAB20, 0x401FAB28, 0x401FAB34, 0x401FAB40,
// 0x401FAB5C, 0x401FAB70, 0x401FAB84, 0x401FAB8C, 0x401FAB9C, 0x401FABA8, 0x401FABB8,
// 0x401FABD4, 0x401FABDC, 0x401FABEC) is PLAIN and its delay slot always runs.
// ===========================================================================================
inline void scrDataSystemDeleteCallBack(void* deletedObj) {
    AOM_MOD_HOOK(scrDataSystemDeleteCallBack, deletedObj);
    // 401faa30 (the jal's delay slot): s1 = a0, and a0 itself is left alone for the callee.
    void* const scriptObj = deletedObj;  // s1

    // 401faa2c/34/38/3c: getSCRDataCtrlWork (0x401FAD70) inlined -- see the banner.
    const std::uintptr_t dataCtrl = reinterpret_cast<std::uintptr_t>(getSCRDataCtrlWork(scriptObj));  // s2
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    // ---- 0x401FAA40..0x401FAB08: run the SCR base-func record list -----------
    std::uint32_t funcListU = 0;
    {
        const std::uint32_t ref = dataCtrlObj->baseFuncList.addr;  // 401faa44
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            funcListU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const std::int32_t funcList = static_cast<std::int32_t>(funcListU);  // s0 (401faaa4)
    if (funcList != 0) {                                                 // 401faaa8 (LIKELY)
        std::uintptr_t rec = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(funcList));
        std::uint32_t fn = reinterpret_cast<const SCRBaseFuncDef*>(rec)->func;  // 401faab0
        while (fn != 0) {                                                       // 401faab4 / 401fab04
            // 401faaf8 `jalr ra,v1`.  Its delay slot `sw v0,0(sp)` stores the v0 set at
            // 0x401FAAC0 (`addiu v0,s0,60`), i.e. &rec+0x3C -- the ninth argument, on the stack.
            const SCRBaseFuncDef* const row = reinterpret_cast<const SCRBaseFuncDef*>(rec);
            aomcc_scr_execBaseFuncRecord(
                fn,
                scriptObj,                                                              // 401faae4
                row->intArg[0],                                                         // 401faac4
                row->intArg[1],                                                         // 401faac8
                row->longArg[0],                                                        // 401faaec
                row->longArg[1],                                                        // 401faaf0
                static_cast<std::uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[0])),  // 401faacc
                static_cast<std::uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[1])),  // 401faad4
                static_cast<std::uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[2])),  // 401faadc
                static_cast<std::uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[3])),  // 401faac0/fc
                row->floatArg[0],                                                       // 401faad0
                row->floatArg[1],                                                       // 401faad8
                row->floatArg[2],                                                       // 401faae0
                row->floatArg[3]);                                                      // 401faae8
            rec += sizeof(SCRBaseFuncDef);                                              // 401faaf4
            fn = reinterpret_cast<const SCRBaseFuncDef*>(rec)->func;                    // 401fab00
        }
    }

    // ---- 0x401FAB0C..0x401FABF0: unload every stage still named on the stage list ----
    // Loaded at 0x401FAB0C on the fall-through path and at 0x401FAAAC (the branch-likely delay
    // slot) on the empty-list path -- the same word either way.
    std::uint32_t stageListU = 0;
    {
        const std::uint32_t ref = dataCtrlObj->stageList.addr;  // 401fab0c
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            stageListU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const std::int32_t stageList = static_cast<std::int32_t>(stageListU);  // s0 (401fab6c)
    if (stageList != 0) {                                                  // 401fab70
        const std::uint32_t* entry =
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(stageList)));
        // 401fab78..9c tests the first element, then 0x401FABA8 enters the loop at its condition
        // (401fabcc..ec), the same test: only the back-reference target is checked, not the sentinel.
        for (;;) {
            const std::uint32_t ref = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry));
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t target =
                tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (target == 0)
                break;
            if (stagemanager_checkstageAlreadyLoadRequestedByStrptr(entry) != 0) {  // 401fabb0/b8
                stagemanager_unloadstageByStrptr(entry);                            // 401fabc0
            }
            entry += 1;  // 401fabc8 (s0 += 4)
        }
    }

    // ---- 0x401FABF4..0x401FAC14: tear the two work blocks down -------------------------
    deleteUserPathWork(static_cast<int>(dataCtrl));  // 401fabf4/f8
    deleteGazeCtrlWork(
        static_cast<int>(reinterpret_cast<uintptr_t>(&dataCtrlObj->gazeCtrlWork)));  // 401fabfc / 401fac10 (tail j)
}

}  // namespace gamecore
