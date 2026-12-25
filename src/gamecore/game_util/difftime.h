#pragma once

#include "game_util_decls.h"

namespace gamecore {
// Exact port of difftime (PREVIEW GAMECORE 0x40208DA0):
// UPGRADED: mods -- difftime is hookable
inline double difftime(long long time1, long long time0) {
    AOM_MOD_HOOK(difftime, time1, time0);
    // On PC, use standard library implementation
    return std::difftime(static_cast<std::time_t>(time1), static_cast<std::time_t>(time0));
}

}  // namespace gamecore
