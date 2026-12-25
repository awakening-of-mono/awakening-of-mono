#pragma once

#include <cstdint>
#include "replay_struct.h"

// Unknown GAMECORE functions in 0x401c6xxx range

// Exact port of GetReplayNextPhase (RETAIL GAMECORE 0x401C6F00)
// UPGRADED: mods -- GetReplayNextPhase is hookable
inline int32_t GetReplayNextPhase() {
    AOM_MOD_HOOK(GetReplayNextPhase);
    int32_t currentPhase = g_Replay()->phase;

    if (currentPhase == 8) {
        return 1;
    } else if (currentPhase == 9) {
        return 2;
    } else if (currentPhase < 10) {
        return 0;
    } else if (currentPhase == 11) {
        return 3;
    } else if (currentPhase == 13) {
        return 4;
    }

    return 0;
}
