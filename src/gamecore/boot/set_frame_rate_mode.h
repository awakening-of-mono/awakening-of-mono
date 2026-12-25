#pragma once

#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below

namespace gamecore {
// Exact port of setFrameRateMode (PREVIEW GAMECORE 0x4010B8A0)
// UPGRADED: mods -- setFrameRateMode is hookable
inline void setFrameRateMode() {
    AOM_MOD_HOOK(setFrameRateMode);
    const int64_t frameRateValue = iosGetTCount();  // jal 0x40000B78 (import)

    dummyCount() = frameRateValue;                                             // sd v0,0(s0)
    *reinterpret_cast<int64_t*>(&gcGlobal()->curTick) = frameRateValue;        // sd v0,-28672(v1) = gcGlobalVar+0

    accumulateTimingAndUpdate();  // j 0x4010B178 (tail call)
}
}  // namespace gamecore
