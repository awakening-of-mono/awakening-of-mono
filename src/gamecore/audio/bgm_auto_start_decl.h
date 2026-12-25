#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// --- BGM (background music) functions ---

// Forward declaration for bgmAutoStart (skipped - PS2 SPU2 hardware)
extern uint32_t bgmAutoStart(uint32_t voiceSetup, uint32_t attr, uint64_t hook, uint32_t hookArg);

// Global for BGM environment tick processing mask (at 0x40100000 in GAMECORE)
extern uint32_t& g_bgmEnvTickProckMask;

}  // namespace gamecore
