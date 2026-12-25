#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"

// Exact port of getAimIKWork (RETAIL GAMECORE 0x402244D0)
// UPGRADED: mods -- getAimIKWork is hookable
inline uint32_t getAimIKWork(std::int32_t objHandle) {
    AOM_MOD_HOOK(getAimIKWork, objHandle);
    ::manager::CharacterClass* obj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    return obj->workModules[1];
}
