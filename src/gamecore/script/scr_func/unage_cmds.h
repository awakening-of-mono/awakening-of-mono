#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"

#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../boss/boss_chara_work_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {
// Exact port of SCRFuncUnageIncTblIdx (RETAIL GAMECORE 0x401CD3E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4080 -- character work offsets
// UPGRADED: mods -- SCRFuncUnageIncTblIdx is hookable
inline void SCRFuncUnageIncTblIdx(void* obj) {
    AOM_MOD_HOOK(SCRFuncUnageIncTblIdx, obj);
    uint32_t* pIdx = &static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj))->tblIdx;
    *pIdx = (*pIdx + 0x11) & 0x1f;
}

// Exact port of SCRFuncUnageInitBossNotParentTime (RETAIL GAMECORE 0x401CD418)
// UPGRADED: mods -- SCRFuncUnageInitBossNotParentTime is hookable
inline void SCRFuncUnageInitBossNotParentTime(void* obj) {
    AOM_MOD_HOOK(SCRFuncUnageInitBossNotParentTime, obj);
    ::gamecore::UnagiWork* const aiWork =
        static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cd420: a0 forwarded
    aiWork->attainSpeedLowered = 0;                                      // 401cd42c
    aiWork->bossNotParentTime = 0.0f;                                    // 401cd430
}

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptObj);
extern int getPlayerColCont2(uint32_t param);
inline uint32_t setAttainSpeedWormCtrlWork(float attainSpeed, intptr_t wormWorkAddr);

// Exact port of SCRFuncUnageMainBossNotParentTime (RETAIL GAMECORE 0x401CD440)
// UPGRADED: mods -- SCRFuncUnageMainBossNotParentTime is hookable
// UNRECOVERABLE: how many unused parameter slots sit between a0 and t2.  a1, a2, a3, t0 and t1
// are each WRITTEN before they are ever read (0x401CD474 a1, 0x401CD480 a2, 0x401CD51C a3,
// 0x401CD530 t0, and t1 is never touched), so the disassembly cannot distinguish five unused
// arguments from no arguments in those slots.  CHOICE: declare only the two registers that are
// genuinely read, the object and the reference.  TIE-BREAKER: the other NICO-script commands
// declare only the registers they read, and nothing in src/ calls this symbol.
inline void SCRFuncUnageMainBossNotParentTime(void* obj, uint32_t* focusDefRef) {
    AOM_MOD_HOOK(SCRFuncUnageMainBossNotParentTime, obj, focusDefRef);
    // 401cd458 jal; delay slot 401cd45c is `daddu s1,t2,zero`, so a0 is unwritten from the
    // entry (saved to s2 at 401cd448) to the call, and 401cd460 re-feeds that same s2 to
    // getSCRDataCtrlWork below -- the two calls take one object between them.
    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));

    // 401cd460/64 getSCRDataCtrlWork(obj) -- a0 is set explicitly, so this is the one-argument
    // form, not the zero-argument "current script object" overload.
    ::gamecore::SCRDataCtrlWork* const scrWork = getSCRDataCtrlWork(obj);

    // 401cd46c/70: +0x4078 is a 4-byte PS2 pointer field (`lw`).
    const int colCont2 = getPlayerColCont2(scrWork->playerObj.addr);

    // 401cd474/78/7c/80/84
    if (ColCont2_IsColStatus(colCont2, 1, 1) != 0) {
        aiWork->bossNotParentTime = 0.0f;  // 401cd490
    } else {
        // 401cd498/9c/a0/a4 -- gcGlobalVar+0x180, the per-frame delta.
        aiWork->bossNotParentTime += gcGlobal()->gameDelta;
    }

    if (reinterpret_cast<::gamecore::WormCtrlWork*>(aiWork->scrDataCtrlWork10.moveCtrlWork)->offsetHeightLock ==
        0) {  // 401cd4a8/ac
        return;
    }
    if (aiWork->attainSpeedLowered != 0) {  // 401cd4b4/b8
        return;
    }

    // Inlined packed script-data reference decode from $t2 (WITH the index*stride term).
    uint32_t encoded = *focusDefRef;                                                             // 401cd4c0
    uint32_t offset = encoded & ::kernel::ps2mem::kBackRefOffsetMask;                            // 401cd4c8/cc
    uint32_t block = 0;                                                                          // 401cd4e0
    if (offset != 0) {                                                                           // 401cd4d0
        block = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(focusDefRef) - offset);  // 401cd4d4/dc
    }

    uint32_t record = 0;                                                    // 401cd518
    if (block != 0 && block != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 401cd4e4 / f0
        uint32_t index =
            (encoded >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 401cd4f4/fc
        uint32_t base = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))
                ->dataAdrs);  // 401cd500
        uint32_t stride =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(block))->type.addr)
                ->recordSize;            // 401cd4f8/504
        record = base + index * stride;  // 401cd508/510
    }

    // 401cd51c -- the binary reads this unconditionally, even when record == 0.
    const uint32_t nodeHandle =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(record)->focusNode);

    // sp+0 the position out, sp+16 the quaternion out.
    alignas(16) float posOut[4];
    alignas(16) float quatOut[4];
    ::manager::GetMotionNodeQuaternionPos(  // 401cd524..530
        quatOut, posOut, reinterpret_cast<uint8_t*>(obj), static_cast<int32_t>(nodeHandle), 1);

    if (22.0f <= posOut[1]) {            // 401cd534..544
        aiWork->attainSpeedLowered = 1;  // 401cd548/554
        setAttainSpeedWormCtrlWork(
            4.0f,                                                                                   // 401cd54c/50/58
            static_cast<int>(reinterpret_cast<intptr_t>(aiWork->scrDataCtrlWork10.moveCtrlWork)));  // 401cd55c
    } else {
        setAttainSpeedWormCtrlWork(
            5.0f,                                                                                   // 401cd568/6c/70
            static_cast<int>(reinterpret_cast<intptr_t>(aiWork->scrDataCtrlWork10.moveCtrlWork)));  // 401cd574
    }
}
}  // namespace gamecore
