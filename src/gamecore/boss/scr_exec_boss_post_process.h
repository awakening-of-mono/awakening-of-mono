#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of SCRExecBossPostProcess (RETAIL GAMECORE 0x4013EC98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401394F8 -- both builds are the same two words
// UPGRADED: mods -- SCRExecBossPostProcess is hookable
// Empty on purpose: the body is 03e00008 `jr ra`, 00000000 `nop`.
inline void SCRExecBossPostProcess(std::uint32_t bossObj) {
    AOM_MOD_HOOK(SCRExecBossPostProcess, bossObj);
}

}  // namespace gamecore

#include "../boss/boss_common.h"
