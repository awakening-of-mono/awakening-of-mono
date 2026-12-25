#pragma once
#include "demo_decls.h"

namespace gamecore {

inline void activeDemoCancel(int demoId);

// Exact port of activeDemoAbort (RETAIL GAMECORE 0x4010EB28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E240 -- activedemoInfo is 0x10 bytes: id at +8, handle at +0xC (preview +4/+8)
// UPGRADED: mods -- activeDemoAbort is hookable
inline void activeDemoAbort() {
    AOM_MOD_HOOK(activeDemoAbort);
    if (g_activeDemoHandle != 0) {
        activeDemoCancel(static_cast<int>(g_activeDemoId));
    }
}
}  // namespace gamecore
