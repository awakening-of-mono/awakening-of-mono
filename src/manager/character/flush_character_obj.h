#pragma once

#include "character_class_struct.h"
// Exact port of FlushCharacterObj (RETAIL MANAGER 0x40245E68)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241A10 -- character class offsets
// UPGRADED: mods -- FlushCharacterObj is hookable
//   Gets CharacterClass from obj (types 0x09 or 0x16).
//   Calls series of flush/reset functions on character subsystems.
inline void FlushCharacterObj(uint8_t* obj) {
    AOM_MOD_HOOK(FlushCharacterObj, obj);
    // Get CharacterClass based on obj type
    uint8_t* charClass = obj + 0x90;
    ::manager::CharacterClass* charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;

    // Type 0x09 or 0x16 use obj+0x90, otherwise nullptr
    if (objType != ::kernel::kScriptCharObj && objType != ::kernel::kScriptLwsOrientObj) {
        charClass = nullptr;
        charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    }

    // Call flush functions on character class
    charrootdyn_resetHColFindFlag(charClass);                                     // Reset collision flag 1
    charrootdyn_resetVColFindFlag(charClassObj);                                  // Reset collision flag 2
    charrootdyn_resetVColEdgeFindFlag(charClassObj);                              // Reset collision flag 3
    charrootdyn_resetChainFindStatus(charClass);                                  // Reset collision flag 4
    charrootdyn_resetkeepcolhitstatus(charClassObj);                              // Reset collision flag 5
    ReleaseCollisionFinder(&charClassObj->collisionFinderCount);                  // Release collision finder
    ReleaseCollisionEdgeLinkDB(&charClassObj->collisionEdgeLinkDB);               // Cleanup finder state
    FlushLayoutObj(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));  // Flush layout
    FlushJudgeVolumeObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));  // Final cleanup
}
