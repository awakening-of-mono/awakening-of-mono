#pragma once
#include "scr_condition_decls.h"
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {

// Exact port of SCRConditionModeStatusByGameObj (RETAIL GAMECORE 0x402204F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDF98 -- script control work offsets
// UPGRADED: mods -- SCRConditionModeStatusByGameObj is hookable
inline bool SCRConditionModeStatusByGameObj(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionModeStatusByGameObj, gameObjRef, packedRef);
    // Extract game object reference from gameObjRef
    uint32_t objRelOffset = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int objSheet;
    if (objRelOffset == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) - objRelOffset);
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    if (gameObj == 0 || ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj == 0) {
        return false;
    }

    int objID = static_cast<int>(::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
    std::int32_t aiWork = static_cast<std::int32_t>(CheckSCRCharaAIWorkPtr(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(objID)))));
    if (aiWork == 0) {
        return false;
    }

    ::gamecore::SCRDataCtrlWork* objCtrl =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(objID)));

    // Extract mode parameter from packedRef
    uint32_t modeRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int modeSheet;
    if (modeRelOffset == 0) {
        modeSheet = 0;
    } else {
        modeSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - modeRelOffset);
    }

    int modeRecord;
    if (modeSheet == 0 || static_cast<uint32_t>(modeSheet) == static_cast<uint32_t>(DldSysUndefSymbol)) {
        modeRecord = 0;
    } else {
        modeRecord = static_cast<int>(
                         ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(modeSheet))
                             ->dataAdrs) +
                     (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                         static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                              static_cast<std::uint32_t>(modeSheet))
                                              ->type->recordSize);
    }

    return modeRecord == static_cast<int>(objCtrl->nowMode.addr);
}

// Exact port of SCRConditionModeStatusByMySelf (RETAIL GAMECORE 0x40220620)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE0C0 -- script control work offsets
// UPGRADED: mods -- SCRConditionModeStatusByMySelf is hookable
inline bool SCRConditionModeStatusByMySelf(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionModeStatusByMySelf, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    // Extract mode parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int modeRecord = 0;
    int sheet = 0;

    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    if (sheet != 0 && static_cast<uint32_t>(sheet) != DldSysUndefSymbol) {
        modeRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    return modeRecord == static_cast<int>(ctrl->nowMode.addr);
}

// Exact port of SCRConditionSpecifiedModeByMySelf (RETAIL GAMECORE 0x40220730)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE148 -- script control work offsets
// UPGRADED: mods -- SCRConditionSpecifiedModeByMySelf is hookable
inline uint32_t SCRConditionSpecifiedModeByMySelf(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionSpecifiedModeByMySelf, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    if (ctrl->modeChanged != 0) {
        uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int sheet;
        if (relOffset == 0) {
            sheet = 0;
        } else {
            sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
        }

        int modeRecord;
        if ((sheet == 0) || (sheet == static_cast<int>(DldSysUndefSymbol))) {
            modeRecord = 0;
        } else {
            modeRecord =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
                ((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                         ->type->recordSize);
        }

        if (modeRecord == static_cast<int>(ctrl->oldMode.addr)) {
            return 1;
        }
    }
    return 0;
}

// Exact port of SCRConditionModeShiftByMySelf (RETAIL GAMECORE 0x402207D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE1E8 -- script control work offsets
// UPGRADED: mods -- SCRConditionModeShiftByMySelf is hookable
inline uint32_t SCRConditionModeShiftByMySelf(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionModeShiftByMySelf, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    if (ctrl->modeChanged == 0) {
        return 0;
    }

    // Extract packed pointer for mode ID
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int modeRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        modeRecord = 0;
    } else {
        modeRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    return (modeRecord == static_cast<int>(ctrl->nowMode.addr)) ? 1 : 0;
}

// Exact port of SCRConditionTargetAttrOfInside (RETAIL GAMECORE 0x402208C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE2A0 -- script control work offsets
// UPGRADED: mods -- SCRConditionTargetAttrOfInside is hookable
inline bool SCRConditionTargetAttrOfInside(void* ctx, uint64_t attrMask, uint64_t attrExpected) {
    AOM_MOD_HOOK(SCRConditionTargetAttrOfInside, ctx, attrMask, attrExpected);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    uint64_t targetAttr = ctrl->targetAttr;
    return attrExpected == (targetAttr & attrMask);
}
}  // namespace gamecore
