#pragma once
#include <cstdint>
#include "lws_anime_mode_base_struct.h"

// Exact port of setLwsModeFlag (PREVIEW GAMECORE 0x401CE2F0)
// Name invented: not in the binary
// UPGRADED: mods -- setLwsModeFlag is hookable
inline std::uintptr_t setLwsModeFlag(void* obj, std::uintptr_t value) {
    AOM_MOD_HOOK(setLwsModeFlag, obj, value);
    ::gamecore::LwsAnimeModeBase* const modeBase = static_cast<::gamecore::LwsAnimeModeBase*>(obj);
    modeBase->lwsAnimation.addr = static_cast<uint32_t>(value);

    if (value != 0) {
        return 1;
    }

    uint32_t modeInterpState = static_cast<uint32_t>(modeBase->interpState);

    if (modeInterpState == ::gamecore::kLwsInterpEnd) {
        return 0;
    }

    return 1;
}
