#pragma once

#include "../../manager/character/script_class_struct.h"
#include "scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of GetSCRCharaAIWorkPtr (RETAIL GAMECORE 0x40194728)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401872F0 -- the AI work pointer is the container's +0x1200
// UPGRADED: mods -- GetSCRCharaAIWorkPtr is hookable
void* GetSCRCharaAIWorkPtr(void* obj) {
    AOM_MOD_HOOK(GetSCRCharaAIWorkPtr, obj);
    ::manager::ScriptCharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj))));
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(cc->aiWork.addr));
}

// Exact port of getSCRDataCtrlWork (PREVIEW GAMECORE 0x401FAD70)
// UPGRADED: mods -- getSCRDataCtrlWork is hookable
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj) {
    AOM_MOD_HOOK(getSCRDataCtrlWork, obj);
    const std::uint32_t aiWork =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(obj)));
    return ::kernel::ps2mem::ps2ptr<SCRDataCtrlWork>((aiWork + 0x13u) & ~0xFu);
}

}  // namespace gamecore
