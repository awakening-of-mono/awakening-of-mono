#pragma once

#include <cstdint>

namespace gamecore {

inline void scrRun();
// Exact port of CancelCaptionSubThreadAll (PREVIEW GAMECORE 0x401113A0), 13 instructions.
// UPGRADED: mods -- CancelCaptionSubThreadAll is hookable
void CancelCaptionSubThreadAll() {
    AOM_MOD_HOOK(CancelCaptionSubThreadAll);
    captionSubThreadRunning() = 0;
    scrRun();
    captionSubThreadRunning() = 1;
}

}  // namespace gamecore
