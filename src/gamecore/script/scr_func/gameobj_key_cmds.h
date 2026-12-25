#pragma once
#include "scr_func_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"
#include "../scr_mode_status_struct.h"

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}

namespace manager {
uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag);
}

extern int getGameClearCnt();

namespace gamecore {

extern uint32_t setGameFlagForGameObj(uint64_t obj);
extern void createScrEventDemoManager(int durationBits, int obj, int lws, int lwsMode, int bgm, int flagId,
                                      int64_t activeFlagId, int condList, int clsFlagId, int spawnChild, int gateFlags);

// Exact port of SCRFuncSendKeyToGameObj (PREVIEW GAMECORE 0x401F5F78):
// UPGRADED: mods -- SCRFuncSendKeyToGameObj is hookable
inline void SCRFuncSendKeyToGameObj(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRFuncSendKeyToGameObj, gameObjRef, packedRef);
    // Resolve sender object from $t1 (no array index/stride term).
    int senderSheet;
    uint32_t senderOff = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (senderOff == 0) {
        senderSheet = 0;
    } else {
        senderSheet = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(gameObjRef) - senderOff);
    }
    int gameObj;
    if (senderSheet == 0 || senderSheet == static_cast<int>(DldSysUndefSymbol)) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(senderSheet))->dataAdrs);
    }

    // Resolve key descriptor from the on-stack arg (applies index*stride).
    int keySheet;
    uint32_t keyOff = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (keyOff == 0) {
        keySheet = 0;
    } else {
        keySheet = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(packedRef) - keyOff);
    }
    int keyDef;
    if (keySheet == 0 || keySheet == static_cast<int>(DldSysUndefSymbol)) {
        keyDef = 0;
    } else {
        keyDef =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(keySheet))->dataAdrs) +
            ((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(keySheet))
                                     ->type->recordSize);
    }

    if (gameObj != 0 &&
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj != 0 &&
        keyDef != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(
                ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj),
            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(keyDef))->statusBit);
    }
}

// Exact port of SCRFuncResetKeyToGameObj (PREVIEW GAMECORE 0x401F6060):
// UPGRADED: mods -- SCRFuncResetKeyToGameObj is hookable
inline void SCRFuncResetKeyToGameObj(uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRFuncResetKeyToGameObj, gameObjRef);
    int sheet;
    uint32_t off = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (off == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(gameObjRef) - off);
    }
    int gameObj;
    if (sheet == 0 || sheet == static_cast<int>(DldSysUndefSymbol)) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheet))->dataAdrs);
    }

    if (gameObj != 0 &&
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj != 0) {
        ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj)));
    }
}

// Exact port of SCRFuncOutsideSendKeyToGameObj (RETAIL GAMECORE 0x402177A8)
// UPGRADED: mods -- SCRFuncOutsideSendKeyToGameObj is hookable
inline void SCRFuncOutsideSendKeyToGameObj(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRFuncOutsideSendKeyToGameObj, gameObjRef, packedRef);
    // Resolve sender object from $t1 (no array index/stride term).
    int senderSheet;
    uint32_t senderOff = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 402177b4/bc
    if (senderOff == 0) {                                                     // 402177c0
        senderSheet = 0;                                                      // 402177d8
    } else {
        senderSheet = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(gameObjRef) - senderOff);
    }
    int gameObj;
    // 402177c8/d0
    if (senderSheet == 0 || senderSheet == static_cast<int>(DldSysUndefSymbol)) {  // 402177dc / e8 (beql)
        gameObj = 0;                                                               // 402177ec / f8
    } else {
        gameObj =
            static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(senderSheet))
                                 ->dataAdrs);  // 402177f4
    }

    // Resolve key descriptor from the on-stack arg (applies index*stride).
    int keySheet;
    uint32_t keyOff = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 40217800/08
    if (keyOff == 0) {                                                    // 4021780c
        keySheet = 0;                                                     // 40217820
    } else {
        keySheet = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(packedRef) - keyOff);  // 40217810/18
    }
    int keyDef;
    if (keySheet == 0 || keySheet == static_cast<int>(DldSysUndefSymbol)) {  // 40217824 / 30
        keyDef = 0;                                                          // 40217858
    } else {
        keyDef =
            static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(keySheet))
                                 ->dataAdrs)  // 40217840
            +
            ((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask)  // 40217834/3c
                *
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(keySheet))
                                     ->type->recordSize);
    }  // 40217838/44/48/50

    if (gameObj != 0 &&
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj != 0 &&
        keyDef != 0) {
        ::manager::CharaCtrlSetOutsideScriptCtrlStatus(  // 4021787c tail j
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj)),  // 40217864
            static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(keyDef))
                                 ->statusBit));  // 40217878
    }
}

}  // namespace gamecore
