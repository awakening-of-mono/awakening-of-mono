#pragma once

#include "seamless_stage_decls.h"

namespace gamecore {
// Exact port of bgmStageInit (PREVIEW GAMECORE 0x4012D060): nop (empty function).
// UPGRADED: mods -- bgmStageInit is hookable
inline void bgmStageInit() {
    AOM_MOD_HOOK(bgmStageInit);
}

}  // namespace gamecore
