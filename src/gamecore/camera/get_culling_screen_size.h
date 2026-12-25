#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getCullingScreenSize (PREVIEW GAMECORE 0x4010A888)
// UPGRADED: mods -- getCullingScreenSize is hookable
inline void* getCullingScreenSize() {
    AOM_MOD_HOOK(getCullingScreenSize);
    return reinterpret_cast<void*>(&::cullingScreenSize());
}

}  // namespace gamecore
