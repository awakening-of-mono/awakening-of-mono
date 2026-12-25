#pragma once
#include "../../stage/stage_layout_struct.h"

#include "scr_func_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of SCRFuncSetDispFlagGameObj (RETAIL GAMECORE 0x40217738)
// UPGRADED: mods -- SCRFuncSetDispFlagGameObj is hookable
inline void SCRFuncSetDispFlagGameObj(int dispFlag, uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRFuncSetDispFlagGameObj, dispFlag, gameObjRef);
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
        ::manager::SetLayoutObjAccessSwitchThisObjOnly(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj))),
            dispFlag);
    }
}

}  // namespace gamecore
