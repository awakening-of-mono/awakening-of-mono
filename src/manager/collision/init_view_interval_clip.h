#pragma once

#include "../character/character_class_struct.h"

// Exact port of InitViewIntervalClip (RETAIL MANAGER 0x4029A4D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40290200 -- character class offsets
// UPGRADED: mods -- InitViewIntervalClip is hookable
inline void InitViewIntervalClip(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(InitViewIntervalClip, charClass);
    uint32_t zero = 0;
    uint32_t defVal = 0xbd088888;  // -0.0333f
    std::memcpy(&charClass->viewClipResult, &zero, 4);
    std::memcpy(&charClass->viewClipLastValue, &defVal, 4);
    std::memcpy(&charClass->viewClipAccum, &zero, 4);
}
