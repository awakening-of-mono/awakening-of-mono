#pragma once
#include "scr_mode_status_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

#include <cstdint>
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

// Global at 0x40032f94 â€” "self-script" marker; equality with this means the
// resolved object pointer refers to the running script itself (skip dispatch).
// Declared as int in caption_display.h / boss.h; keep types compatible.

// Exact port of SCRSetScriptKeyToWallObject (RETAIL GAMECORE 0x40143B80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013E180 -- character class offsets
// UPGRADED: mods -- SCRSetScriptKeyToWallObject is hookable
inline void SCRSetScriptKeyToWallObject(int scriptCtxArg, void* refSlot) {
    AOM_MOD_HOOK(SCRSetScriptKeyToWallObject, scriptCtxArg, refSlot);
    ::manager::CharacterClass* charaClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptCtxArg)))));
    if (charaClass->vColFindInfo.linked == 0) {
        return;
    }

    std::int32_t wallObj = ::manager::GetGeometryPointerObject(&charaClass->vColFindInfo.geometryPointer);
    if (wallObj == 0) {
        return;
    }

    uint8_t* s0 = reinterpret_cast<uint8_t*>(refSlot);
    uint32_t packedRef = *reinterpret_cast<uint32_t*>(s0);
    uint32_t lowOff = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;

    int sheetBase = 0;
    if (lowOff != 0) {
        sheetBase = *reinterpret_cast<int*>(s0 - lowOff);
    }

    int ctrlDef = 0;
    if (sheetBase != 0 && sheetBase != static_cast<int>(DldSysUndefSymbol)) {
        uint32_t idx = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        int entryTbl = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->type.addr);
        int subBase = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->dataAdrs);
        int stride = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(entryTbl))->recordSize);
        ctrlDef = subBase + static_cast<int>(idx) * stride;
    }

    int keyVal = (ctrlDef != 0) ? static_cast<int>(::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(
                                                       static_cast<std::uint32_t>(ctrlDef))
                                                       ->statusBit)
                                : 0;
    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(wallObj)), keyVal);
}

}  // namespace gamecore
