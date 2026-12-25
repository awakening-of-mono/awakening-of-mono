#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include "nico_script_funcs_decls.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {
inline void aom_coopFruitEaten(std::uint32_t tree, std::uint32_t fruit);   // link/bridges/coop_pickups.h
inline void aom_skinsFruitEaten(std::uint32_t tree, std::uint32_t fruit);  // ui/skins_record_backend.h

// Exact port of nico_setFruitsFlag (RETAIL GAMECORE 0x401146E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401125D0 -- container tail offsets
// UPGRADED: coop -- the eaten fruit's tree starts its regrow time (coop_fruit_regrow_minutes)
// UPGRADED: skins -- the Western Cape watermelon (tree 0xFFFFFFFF, fruit -1) unlocks the ICO mark
// UPGRADED: mods -- nico_setFruitsFlag is hookable
inline void nico_setFruitsFlag(uint32_t objId) {
    AOM_MOD_HOOK(nico_setFruitsFlag, objId);
    ::manager::ScriptLwsOriClass* const lwsOri =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(reinterpret_cast<uintptr_t>(
            ::manager::GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)))));
    fruitsFlagSet(static_cast<uint32_t>(lwsOri->treeId), static_cast<uint32_t>(lwsOri->fruitId));
    aom_coopFruitEaten(static_cast<uint32_t>(lwsOri->treeId), static_cast<uint32_t>(lwsOri->fruitId));
    aom_skinsFruitEaten(static_cast<uint32_t>(lwsOri->treeId), static_cast<uint32_t>(lwsOri->fruitId));
}

// Exact port of nico_checkTreeAllFruitsAlreadyTaken (PREVIEW GAMECORE 0x40112690)
// UPGRADED: mods -- nico_checkTreeAllFruitsAlreadyTaken is hookable
inline bool nico_checkTreeAllFruitsAlreadyTaken(int treeId) {
    AOM_MOD_HOOK(nico_checkTreeAllFruitsAlreadyTaken, treeId);
    for (int i = 0; i < 0x20; ++i) {
        if (fruitsFlagChk(treeId, i) == 0) {
            return false;
        }
    }
    return true;
}

}  // namespace gamecore
