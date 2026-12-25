#pragma once
#include "../../stage/stage_layout_struct.h"

#include "scr_func_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include <cstdint>

namespace gamecore {
// Exact port of SCRFuncStartGameObjectLWS (PREVIEW GAMECORE 0x401F6728):
// UPGRADED: mods -- SCRFuncStartGameObjectLWS is hookable
inline void SCRFuncStartGameObjectLWS(int playMode, std::int32_t setGameFlag, uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRFuncStartGameObjectLWS, playMode, setGameFlag, gameObjRef);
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
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);
    }

    if (gameObj != 0 &&
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) !=
            0) {
        ::_SCRStartLWS(
            static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj),
            -1, static_cast<uint32_t>(playMode), 0u);
        if (setGameFlag != 0) {
            setGameFlagForGameObj(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj));
        }
    }
}

// Exact port of SCRFuncStartGameObjectLWSCheckStatus (RETAIL GAMECORE 0x40217F50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F67C8 -- script-anim class offsets
// UPGRADED: mods -- SCRFuncStartGameObjectLWSCheckStatus is hookable
inline void SCRFuncStartGameObjectLWSCheckStatus(int playMode, std::int32_t setGameFlag, uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRFuncStartGameObjectLWSCheckStatus, playMode, setGameFlag, gameObjRef);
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
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);
    }

    if (gameObj != 0 &&
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) !=
            0) {
        ::manager::ScriptAnimationClass* animClass =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj)));  // 401f6840
        if (playMode != animClass->playMode) {
            ::_SCRStartLWS(static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(
                                                          static_cast<std::uint32_t>(gameObj))
                                                          ->loadedObj),
                           -1, static_cast<uint32_t>(playMode), 0u);
            if (setGameFlag != 0) {
                setGameFlagForGameObj(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                        ->loadedObj));
            }
        }
    }
}

}  // namespace gamecore
