#pragma once

#include "character_class_struct.h"
namespace manager {

// Exact port of SetCharacterObjDemoCutFinishFlag (RETAIL MANAGER 0x40258128)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402535B8 -- character class offsets
// UPGRADED: mods -- SetCharacterObjDemoCutFinishFlag is hookable
void SetCharacterObjDemoCutFinishFlag(int obj, int flag) {
    AOM_MOD_HOOK(SetCharacterObjDemoCutFinishFlag, obj, flag);
    ::manager::CharacterClass* cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    // reloc2 0x400a35cc `sb s0,4048(v0)` is the jal's next instruction, with no null test: for
    // any type but 9 or 22 the console writes this byte into low RAM.
    cc->demoCutFinishFlag = static_cast<std::uint8_t>(flag);
}

}  // namespace manager
