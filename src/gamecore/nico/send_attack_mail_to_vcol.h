#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "nico_script_funcs_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace gamecore {
// Exact port of nico_SendAttackMailToVCol (RETAIL GAMECORE 0x401123D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111410 -- character class offsets
// UPGRADED: mods -- nico_SendAttackMailToVCol is hookable
inline void nico_SendAttackMailToVCol(void* charaObj) {
    AOM_MOD_HOOK(nico_SendAttackMailToVCol, charaObj);
    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 40111420
    std::int32_t curWeapon = getCurWeapon(charaObj);
    if ((curWeapon != 9) && (charaClass->vColFindInfo.linked != 0)) {
        alignas(16)::manager::GeometryPointer targetGeo;
        ::manager::ConvertGeometryPointerZNormalMode(&targetGeo, &charaClass->vColFindInfo.geometryPointer);
        // a0 is a pointer lane (0x402AC8C8 only dereferences it), and `targetGeo` is a HOST
        // stack buffer that does not fit 32 bits -- the int view truncated it here.
        void* targetObj =
            reinterpret_cast<void*>(static_cast<uintptr_t>(::manager::GetGeometryPointerObject(&targetGeo)));
        int selectedWeapon = getSelectWeapon();
        ::manager::SendCharaAttackMsg(
            static_cast<float>(selectedWeapon), static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)),
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(targetObj)), &targetGeo, ::manager::kDamageWeaponSword);
    }
}

}  // namespace gamecore
