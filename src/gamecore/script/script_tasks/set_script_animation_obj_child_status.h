#pragma once
#include "script_tasks_boss_decls.h"
#include "../../../manager/character/script_class_struct.h"

namespace gamecore {

// Exact port of setScriptAnimationObjChildStatus (RETAIL GAMECORE 0x40114710)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401125F8 -- container tail offsets +0x121C..+0x1224 (preview +0x113C..+0x1144)
// UPGRADED: mods -- setScriptAnimationObjChildStatus is hookable
inline bool setScriptAnimationObjChildStatus(uint64_t obj) {
    AOM_MOD_HOOK(setScriptAnimationObjChildStatus, obj);
    int32_t& g_scriptAnimTreeId = reinterpret_cast<int32_t&>(scriptAnimTreeId());
    int32_t& g_scriptAnimFruitId = scriptAnimFruitId();

    int flagResult = fruitsFlagChk(g_scriptAnimTreeId, g_scriptAnimFruitId);
    ::manager::ScriptLwsOriClass* const scriptObj =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(reinterpret_cast<uintptr_t>(
            ::manager::GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    scriptObj->unused_1220 = 0;
    scriptObj->treeId = g_scriptAnimTreeId;
    scriptObj->fruitId = g_scriptAnimFruitId;
    if (flagResult != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<uint32_t>(obj));
    }
    g_scriptAnimFruitId++;
    return flagResult == 0;
}

}  // namespace gamecore
