#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getScissoringScreenSize (PREVIEW GAMECORE 0x4010A898)
// UPGRADED: mods -- getScissoringScreenSize is hookable
inline void* getScissoringScreenSize() {
    AOM_MOD_HOOK(getScissoringScreenSize);
    return reinterpret_cast<void*>(&::scissoringScreenSize());
}

}  // namespace gamecore
