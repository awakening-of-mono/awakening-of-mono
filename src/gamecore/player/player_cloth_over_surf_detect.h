#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL
#include "../../manager/character/character_class_struct.h"

namespace gamecore {
// Exact port of nico_playerClothOverSurfDetectFunc (RETAIL GAMECORE 0x4017BA28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401728B0 -- character class offsets
// UPGRADED: mods -- nico_playerClothOverSurfDetectFunc is hookable
inline uint32_t nico_playerClothOverSurfDetectFunc(int32_t charObj) {
    AOM_MOD_HOOK(nico_playerClothOverSurfDetectFunc, charObj);
    const ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));  // 401728b8

    bool shallow = true;                      // 401728cc delay slot
    if (charClass->waterIn != 0) {            // 401728c4 lb / c8 beq
        const float threshold = 0.79999995f;  // 0x3F4CCCCC (401728d4 lui 0x3f4c / d8 ori 0xcccc)
        if (threshold < charClass->waterDepth) {
            shallow = false;  // 401728e8
        }
    }
    return shallow;  // 401728fc daddu v0,a0
}

}  // namespace gamecore
