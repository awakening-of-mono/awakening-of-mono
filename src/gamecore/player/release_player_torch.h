#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {
void _gameFlagSet(int bit_index);  // gamecore/gamestat/game_flags.h (GAMECORE 0x40112EE0)
}

extern "C" {
void torchObjRelease(uint64_t obj);
void SCRExecBossPreProcess(uint32_t obj);
void updateScriptDataSystem(uint64_t obj);
void SCRExecBossPostProcess(uint32_t obj);
void scrRunM(int32_t count);
}

// startPairedLWSResources (0x4015B560): body in src/gamecore/script/lws_mode_start.h

// releasePlayerTorch (RETAIL 0x40162220): body in src/gamecore/boss/leo.h

#include "../boss/boss_common.h"
// === end transitional wrapper ===
