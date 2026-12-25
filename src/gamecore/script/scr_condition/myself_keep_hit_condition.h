#pragma once

#include "scr_condition_decls.h"
#include "../../../manager/character/character_class_struct.h"

namespace gamecore {
// Exact port of SCRConditionMyselfKeepHit (RETAIL GAMECORE 0x4021E6B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC418 -- character class offsets; reads through GetCharacterClass
// UPGRADED: mods -- SCRConditionMyselfKeepHit is hookable
inline int SCRConditionMyselfKeepHit(const char* objData) {
    AOM_MOD_HOOK(SCRConditionMyselfKeepHit, objData);
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(const_cast<char*>(objData)));
    return cc->keepColHit;
}

}  // namespace gamecore
