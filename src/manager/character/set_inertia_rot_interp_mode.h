#pragma once

#include <cstdint>
#include "character_class_struct.h"

namespace manager {

// Exact port of SetInertiaRotInterpMode (RETAIL MANAGER 0x40247DE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402440B0 -- character class offsets
// UPGRADED: mods -- SetInertiaRotInterpMode is hookable
inline void SetInertiaRotInterpMode(uint8_t* obj) {
    AOM_MOD_HOOK(SetInertiaRotInterpMode, obj);
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    uint8_t* charClass = nullptr;
    ::manager::CharacterClass* charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);

    if (objType == ::kernel::kScriptCharObj) {
        charClass = obj + 0x90;
        charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        charClass = obj + 0x90;
        charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    }

    if (charClass == nullptr)
        return;

    if (charClassObj->rootRotStatusValid != 0) {
        // Copy 4 × uint64 (32 bytes) from source to dest
        reinterpret_cast<uint64_t&>(charClassObj->inertiaRotStatus.axis[0]) =
            reinterpret_cast<uint64_t&>(charClassObj->rootRotStatus.axis[0]);
        reinterpret_cast<uint64_t&>(charClassObj->inertiaRotStatus.axis[2]) =
            reinterpret_cast<uint64_t&>(charClassObj->rootRotStatus.axis[2]);
        reinterpret_cast<uint64_t&>(charClassObj->inertiaRotStatus.angle) =
            reinterpret_cast<uint64_t&>(charClassObj->rootRotStatus.angle);
        charClassObj->inertiaRotStatus.rotSpeed = charClassObj->rootRotStatus.rotSpeed;
        charClassObj->inertiaRotInterpMode = 1;
    }
}

}  // namespace manager
