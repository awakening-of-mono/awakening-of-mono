#pragma once

#include "character_class_struct.h"
// Exact port of EnableCharacterObjAddParentVelocity (RETAIL MANAGER 0x402488D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402441A0 -- character class offsets
// UPGRADED: mods -- EnableCharacterObjAddParentVelocity is hookable
inline void EnableCharacterObjAddParentVelocity(uint8_t* obj) {
    AOM_MOD_HOOK(EnableCharacterObjAddParentVelocity, obj);
    uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    ::manager::CharacterClass* cc = nullptr;
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
        cc = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    if (cc)
        cc->addParentVelocityDisable = 0;
}
