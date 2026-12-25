#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

// Exact port of GAMEUTIL_get_riding_horse_object (RETAIL GAMECORE 0x401098F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108F38 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_riding_horse_object is hookable
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_riding_horse_object, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40108f44
    if (cc == 0) {
        return 0;  // 40108f4c/50
    }
    const int32_t h = cc->controlTarget;
    return (obj == h) ? 0 : h;  // 40108f58/5c/60
}

}  // namespace gamecore
