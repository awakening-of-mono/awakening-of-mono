#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL
#include "../../manager/character/character_class_struct.h"

namespace gamecore {
// Exact port of updateAimIKWork (RETAIL GAMECORE 0x402244A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402016D8 -- character class offsets
// UPGRADED: mods -- updateAimIKWork is hookable
inline void updateAimIKWork(void* charaObj, const float* vec4) {
    AOM_MOD_HOOK(updateAimIKWork, charaObj, vec4);
    ::manager::CharacterClass* base = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    float* dest = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(base->workModules[1]));

    // Copy 4 floats (16 bytes)
    dest[0] = vec4[0];
    dest[1] = vec4[1];
    dest[2] = vec4[2];
    dest[3] = vec4[3];
}

}  // namespace gamecore
