#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

namespace manager {

// Exact port of FlushRequestViewIntervalClip (RETAIL MANAGER 0x4029A4F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40290220 -- character class offsets
// UPGRADED: mods -- FlushRequestViewIntervalClip is hookable
inline void FlushRequestViewIntervalClip(std::int32_t obj) {
    AOM_MOD_HOOK(FlushRequestViewIntervalClip, obj);
    ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))))
        ->viewClipResult = -1.0f;
}

}  // namespace manager
