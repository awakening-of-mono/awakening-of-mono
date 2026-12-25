#pragma once

#include <cstdint>
#include "script_class_struct.h"
#include "../../kernel/isys/isys_obj_struct.h"

extern "C" void aomcc_charUserFunc_exec(std::uint32_t ps2CodeWord, std::int32_t obj);  // link_bridges.h
namespace manager {

// Exact port of callObjectCallback (RETAIL MANAGER 0x402486E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243F50 -- script class tail +0xE0
// UPGRADED: mods -- callObjectCallback is hookable
// GetScriptCharacterClass is inlined: type==9 ? obj+0x20 : 0, no dereference.
void callObjectCallback(std::intptr_t obj) {
    AOM_MOD_HOOK(callObjectCallback, obj);
    std::uint32_t p = static_cast<std::uint32_t>(static_cast<std::int32_t>(obj));
    if (static_cast<char>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(p))->type) !=
        ::kernel::kScriptCharObj)
        return;
    ::manager::ScriptCharacterClass* workPtr =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(p))->scriptCharacter20;
    std::uint32_t cb = static_cast<std::uint32_t>(workPtr->objectCallback);
    if (cb != 0)
        aomcc_charUserFunc_exec(cb, static_cast<std::int32_t>(p));
}

}  // namespace manager
