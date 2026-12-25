#pragma once

#include "scr_condition_decls.h"

namespace gamecore {
// Exact port of SCRConditionLWSCameraPlay (PREVIEW GAMECORE 0x401FDF40):
// UPGRADED: mods -- SCRConditionLWSCameraPlay is hookable
// Returns 1 while a cutscene (LWS) camera movie is playing; tail-calls to gate.
inline int32_t SCRConditionLWSCameraPlay() {
    AOM_MOD_HOOK(SCRConditionLWSCameraPlay);
    void* cameraman = get_main_cameraman();                    // 401fdf48
    return ::is_playing_lws_movie_now_game_camera(cameraman);  // 401fdf58 (tail j)
}
}  // namespace gamecore
