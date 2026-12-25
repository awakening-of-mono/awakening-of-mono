#pragma once
#include "../../stage/stage_layout_struct.h"
#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow

namespace gamecore {

// Exact port of SCRConditionCheckGameObjLwsPlayMode (RETAIL GAMECORE 0x4021FFF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDA90 -- script-anim class offsets
// UPGRADED: mods -- SCRConditionCheckGameObjLwsPlayMode is hookable
inline bool SCRConditionCheckGameObjLwsPlayMode(void* selfObj, int playMode, uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRConditionCheckGameObjLwsPlayMode, selfObj, playMode, gameObjRef);
    int sheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                        (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    if (sheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);
    }

    if (gameObj == 0)
        return false;
    if (static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) ==
        0)
        return false;

    int lwsHandle = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
    ::manager::ScriptAnimationClass* const animClass =
        ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsHandle)));
    return playMode == animClass->playMode;
}

}  // namespace gamecore
