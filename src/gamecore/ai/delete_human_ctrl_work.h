#pragma once

#include "../game_util/game_util_decls.h"

namespace gamecore {
// Exact port of deleteHumanCtrlWork (PREVIEW GAMECORE 0x401ECB50):
// UPGRADED: mods -- deleteHumanCtrlWork is hookable
//   return;
// Empty destructor/cleanup function (no-op).
inline void deleteHumanCtrlWork(void) {
    AOM_MOD_HOOK(deleteHumanCtrlWork);
    return;
}

// --- Leg Control Work ---

// --- Weapon Release Position ---

// --- Node Data Expression ---

// --- Callback Setters ---

// --- Bar Animation ---

// --- Small Manager System ---

}  // namespace gamecore
