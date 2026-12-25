#pragma once
#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

extern std::int32_t gcCheckStageLoadFinish();              // 0x401197c0
extern void stagemanager_unloadstagecore(uint64_t param);  // 0x401290c0 (stage_manager.h:252)
extern void scrRun();                                      // 0x40187200
extern void sheetMgrLoadSegmentIndex(int, int, int*);      // 0x402D7A10 (gamecore_forwarders.h)
extern uint32_t* gcGetStageData(int);                      // 0x40128838 (stage_manager.h)
extern void processStructArrayWithDependencies(uint32_t,
                                               uint32_t,  // 0x40118BA8 (gamecore/stage/stage_layout_load.h)
                                               uint32_t, uint32_t);
extern int DldSysUndefSymbol;
extern void sheetMgrUnloadSegmentIndex(int, int, int*);  // 0x402D7BE0 (gamecore_forwarders.h)

// Exact port of commonDataLoad (PREVIEW GAMECORE 0x401192A0) — 103 instructions, raw MIPS
// UPGRADED: mods -- commonDataLoad is hookable
inline int commonDataLoad(int32_t* out /* a0 = s2: caller's out-slot, set to -1 */) {
    AOM_MOD_HOOK(commonDataLoad, out);
    const int32_t noReload = -1;  // addiu s3,zero,-1

    // s1 = &SH_StageDataDEFAULT: the runtime-linked stage-data base. g_stageDataBase
    // models the RESOLVED import value (the same symbol gcGetStageData reads).
    const uint32_t stageDataSheet = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));

    int32_t& status = *reinterpret_cast<int32_t*>(::kernel::ps2mem::createPartition(
        0x10, 0x10));  // the 32(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    sheetMgrLoadSegmentIndex(static_cast<int>(stageDataSheet), 0, &status);

    // 0x401192D8-0x40119314: cooperatively yield until the load completes.
    // ((uint32)(status - 0xDEAF) < 2)  <=>  status in {0xDEAF, 0xDEB0} (complete).
    while (static_cast<uint32_t>(status - 0xDEAFu) >= 2u) {
        ::gamecore::scrRun();  // 0x401192F8
    }

    // 0x40119318-0x40119344: back-deref the packed-ref at *(s1+0x10)+0x1C; s0 = (ref != 0).
    const uint32_t hdr = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(stageDataSheet)->dataAdrs;  // v0 = *(s1+16)
    const uint32_t at0 = hdr + 0x1c;                                                                 // a1 = v0+28
    const uint32_t op0 = *::kernel::ps2mem::ps2ptr<uint32_t>(at0);                                   // a0 = *(a1)
    const uint32_t back0 = op0 & ::kernel::ps2mem::kBackRefOffsetMask;  // and v0,a0,0x3ffff
    const int32_t ref0 = back0 ? static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(at0 - back0))
                               : 0;       // subu v0,a1,v0 ; lw / else 0
    const bool hasCommonRef = ref0 != 0;  // sltu s0,zero,v1  (RETURN value)

    // 0x40119344-0x40119354: gcGetStageData(0); s1' = &rootPtn (script pool handle).
    const uint32_t rootPtn = ::kernel::rootPtn;  // lui 0x4003 ; addiu 11592 -- the +0x10-stale import operand
    const uint32_t sd = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gcGetStageData(0)));

    // 0x40119358-0x401193B8: layoutTable = indexedAt(*(sd+4)) — backDeref + sentinel
    // guard + node-table index (nodeTbl=*(obj+0x10); stride=*(*(obj+8)+0xc); idx=(op>>0x12)&0xfff).
    uint32_t layoutTable = 0;  // a0
    {
        const uint32_t at1 = sd + 4;                                                        // a0 = v0+4
        const uint32_t op1 = *::kernel::ps2mem::ps2ptr<uint32_t>(at1);                      // a2 = *(a0)
        const uint32_t back1 = op1 & ::kernel::ps2mem::kBackRefOffsetMask;                  // and v0,a2,0x3ffff
        const uint32_t obj = back1 ? *::kernel::ps2mem::ps2ptr<uint32_t>(at1 - back1) : 0;  // a0 = *(a0-back) / else 0
        if (obj != 0 && static_cast<int32_t>(obj) != DldSysUndefSymbol) {  // beq a0,zero / beq a0,sentinel
            const uint32_t cls = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->type.addr;     // a1 = *(a0+8)
            const uint32_t nodeTbl = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs;  // a0 = *(a0+16)
            const uint32_t stride = ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(cls)->recordSize;   // v1 = *(a1+12)
            const uint32_t index = (op1 >> ::kernel::ps2mem::kBackRefIndexShift) &
                                   ::kernel::ps2mem::kBackRefIndexMask;  // srl v0,a2,18 ; andi 0xfff
            layoutTable = nodeTbl + index * stride;         // mult v0,v0,v1 ; addu a0,a0,v0
        }
    }

    // 0x401193BC-0x401193D0: if the layout table resolved, drive the per-element create.
    if (layoutTable != 0) {                                                // beq a0,zero -> skip
        processStructArrayWithDependencies(layoutTable, rootPtn, 0u, 4u);  // (a0, a1=rootPtn, a2=0, a3=4)
    }

    {
        uint8_t xfer[32];
        std::memcpy(xfer, ::ZeroPoint, 16);
        const float vf0[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // VU0 constant register
        std::memcpy(xfer + 16, vf0, 16);
        std::memcpy(commonDataOrigin(), xfer,
                    16);  // sq a3,0(v1=.bss+0x49d0)
        std::memcpy(commonDataOriginW(), xfer + 16,
                    16);  // sq a2,0(a0=.bss+0x49e0)
    }

    // 0x40119410 / 0x40119424: GAMECORE sect5 data flags. 0x4011942C: caller's out-slot.
    stageReloadRequest() = 1;       // sw v0(=1),-26756(a1)
    stageReloadParam() = noReload;  // sw s3(=-1),-26752(t0)
    *out = noReload;                // sw s3,0(s2)

    return hasCommonRef;  // daddu v0,s0,zero ; jr ra
}

// Exact port of languageMenuUnload (RETAIL GAMECORE 0x4011CDA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40119A50 -- the language menu is segment 0x763
// UPGRADED: mods -- languageMenuUnload is hookable
inline void languageMenuUnload() {
    AOM_MOD_HOOK(languageMenuUnload);
    sheetMgrUnloadSegmentIndex(                                          // 0x4011cdbc tail call
        static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)),  // a0 = &SH_StageDataDEFAULT
        0x763,                                                           // a1 = 1891
        nullptr);                                                        // a2 = 0
}

// Exact port of stagemanager_loadstage_nowait_norefcount (RETAIL GAMECORE 0x4012D158) — the whole
// UPGRADED: mods -- stagemanager_loadstage_nowait_norefcount is hookable
inline void stagemanager_loadstage_nowait_norefcount(unsigned long long segmentIndex) {
    AOM_MOD_HOOK(stagemanager_loadstage_nowait_norefcount, segmentIndex);
    sheetMgrLoadSegmentIndex(                                            // 0x4012d174 tail call
        static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)),  // a0 = &SH_StageDataDEFAULT
        static_cast<int>(segmentIndex),                                  // a1 = the incoming a0
        nullptr);                                                        // a2 = 0
}
}  // namespace gamecore
