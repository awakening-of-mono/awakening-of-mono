#pragma once

#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../kernel/memory/ps2_memory.h"

namespace gamecore {
// Exact port of SCRFuncSetOrientCheckWork (RETAIL GAMECORE 0x40218FE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7668 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetOrientCheckWork is hookable
inline void SCRFuncSetOrientCheckWork(void* ctx, uint32_t* packedRef, uint32_t* orientMotionRef) {
    AOM_MOD_HOOK(SCRFuncSetOrientCheckWork, ctx, packedRef, orientMotionRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    uint32_t ctrlRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    intptr_t ctrlSheet;
    if (ctrlRelOffset == 0) {
        ctrlSheet = 0;
    } else {
        ctrlSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - ctrlRelOffset);
    }
    intptr_t ctrlRecord;
    if ((ctrlSheet == 0) || (static_cast<uint32_t>(ctrlSheet) == DldSysUndefSymbol)) {
        ctrlRecord = 0;
    } else {
        ctrlRecord =
            static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(ctrlSheet)->dataAdrs) +
            ((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(reinterpret_cast<const ::kernel::SheetType*>(
                                     static_cast<std::intptr_t>(static_cast<int>(
                                         reinterpret_cast<const ::kernel::SheetHeader*>(ctrlSheet)->type.addr)))
                                     ->recordSize);
    }
    ctrl->orientCheckCtrl.addr = static_cast<int>(ctrlRecord);

    uint32_t motionRelOffset = *orientMotionRef & ::kernel::ps2mem::kBackRefOffsetMask;
    intptr_t motionSheet;
    if (motionRelOffset == 0) {
        motionSheet = 0;
    } else {
        motionSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(orientMotionRef) - motionRelOffset);
    }
    intptr_t motionRecord;
    if ((motionSheet == 0) || (static_cast<uint32_t>(motionSheet) == DldSysUndefSymbol)) {
        motionRecord = 0;
    } else {
        motionRecord =
            static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(motionSheet)->dataAdrs) +
            ((*orientMotionRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                                     reinterpret_cast<const ::kernel::SheetHeader*>(motionSheet)->type.addr)
                                     ->recordSize);
    }
    ctrl->orientCheckMotion = static_cast<int>(motionRecord);
}

// Exact port of SCRFuncForceSetPerceptionWork (RETAIL GAMECORE 0x402190F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7778 -- script control work offsets
// UPGRADED: mods -- SCRFuncForceSetPerceptionWork is hookable
inline void SCRFuncForceSetPerceptionWork(void* selfObj) {
    AOM_MOD_HOOK(SCRFuncForceSetPerceptionWork, selfObj);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(selfObj);
    forceSetPerceptionWork(selfObj, reinterpret_cast<uint32_t*>(ctrl->perceptionWork));
}

// Exact port of SCRFuncForceRenewLastPos (RETAIL GAMECORE 0x40219128)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F77A8 -- script control work offsets
// UPGRADED: mods -- SCRFuncForceRenewLastPos is hookable
inline void SCRFuncForceRenewLastPos(void* ctx) {
    AOM_MOD_HOOK(SCRFuncForceRenewLastPos, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    // The body inlined here is forceRenewLastPosPerceptionWork, tail-called with a1 = the perception
    // work; it reads the +0x134 position pointer once per copy.
    ::manager::LayoutClass* const geomBase = ctrl->playerLayout.get();
    uint32_t* posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(geomBase->posPtr.addr));

    // Copy to first slot
    uint32_t posY = posCell[1];
    uint32_t posZ = posCell[2];
    uint32_t posW = posCell[3];
    reinterpret_cast<uint32_t&>(ctrl->lastPlayerPos[0]) = posCell[0];
    reinterpret_cast<uint32_t&>(ctrl->lastPlayerPos[1]) = posY;
    reinterpret_cast<uint32_t&>(ctrl->lastPlayerPos[2]) = posZ;
    reinterpret_cast<uint32_t&>(ctrl->lastPlayerPos[3]) = posW;

    // Copy to second slot
    posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(geomBase->posPtr.addr));
    posY = posCell[1];
    posZ = posCell[2];
    posW = posCell[3];
    reinterpret_cast<uint32_t&>(ctrl->lastSeenPlayerPos[0]) = posCell[0];
    reinterpret_cast<uint32_t&>(ctrl->lastSeenPlayerPos[1]) = posY;
    reinterpret_cast<uint32_t&>(ctrl->lastSeenPlayerPos[2]) = posZ;
    reinterpret_cast<uint32_t&>(ctrl->lastSeenPlayerPos[3]) = posW;
}

// Exact port of SCRFuncSetSearchRadius (PREVIEW GAMECORE 0x401F7820):
// UPGRADED: mods -- SCRFuncSetSearchRadius is hookable
inline void SCRFuncSetSearchRadius(void* ctx, float searchRadius) {
    AOM_MOD_HOOK(SCRFuncSetSearchRadius, ctx, searchRadius);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    setSearchRadius(searchRadius, static_cast<int>(ctrlWork));
}
}  // namespace gamecore
