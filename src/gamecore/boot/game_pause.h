#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of ReleaseGame (PREVIEW GAMECORE 0x4010B598)
// UPGRADED: mods -- ReleaseGame is hookable
//   *(gcGlobalVar+0x1ac) &= ~bits.  Clears the requested game-pause flag bits.
void ReleaseGame(int bits) {
    AOM_MOD_HOOK(ReleaseGame, bits);
    uint32_t* flag = reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame);
    *flag = *flag & ~static_cast<uint32_t>(bits);
}

inline void rebaseGameTimeScale();  // boot/game_loop.h, 0x4010BB58

// Exact port of PauseGame (RETAIL GAMECORE 0x4010BEE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B4D0 -- sets the pause bits and tail-calls the shared rebase (0x4010BB58)
// UPGRADED: mods -- PauseGame is hookable
void PauseGame(int bits) {
    AOM_MOD_HOOK(PauseGame, bits);
    uint32_t* const flag = reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame);                       // 4010bef4
    *flag = *flag | static_cast<uint32_t>(bits);                                                      // 4010bef8..04
    rebaseGameTimeScale();                                                                         // 4010bf08 j
}
}  // namespace gamecore
