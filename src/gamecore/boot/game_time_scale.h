#pragma once

#include <cstdint>
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/effects/fs_effect_manager.h"

namespace gamecore {

// Exact port of GetGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010B808)
// UPGRADED: mods -- GetGameAnimeTimeScaleRatio is hookable
//   lui v0,0x4021 ; jr ra ; lwc1 f0,-27756(v0)  =>  return *(float*)0x40209394.
inline float GetGameAnimeTimeScaleRatio() {
    AOM_MOD_HOOK(GetGameAnimeTimeScaleRatio);
    return defaultGameAnimeTimeScaleRatio();
}

// SetDefaultGameAnimeTimeScaleRatio (preview 0x4010B850):
//   lui v0,0x4021 ; jr ra ; swc1 f12,-27756(v0)  =>  *(float*)0x40209394 = f12.
// Exact port of SetDefaultGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010b850)
// UPGRADED: mods -- SetDefaultGameAnimeTimeScaleRatio is hookable
inline void SetDefaultGameAnimeTimeScaleRatio(float v) {
    AOM_MOD_HOOK(SetDefaultGameAnimeTimeScaleRatio, v);
    defaultGameAnimeTimeScaleRatio() = v;
}

// RestoreDefaultGameAnimeTimeScaleRatio (preview 0x4010B838):
//   at = 0x3f666666 (0.9f) ; lui v0,0x4021 ; jr ra ; swc1 f0,-27756(v0)
//   =>  *(float*)0x40209394 = 0.9f.
// Exact port of RestoreDefaultGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010b838)
// UPGRADED: mods -- RestoreDefaultGameAnimeTimeScaleRatio is hookable
inline void RestoreDefaultGameAnimeTimeScaleRatio() {
    AOM_MOD_HOOK(RestoreDefaultGameAnimeTimeScaleRatio);
    defaultGameAnimeTimeScaleRatio() = 0.9f;  // 0x3f666666
}

inline void accumulateTimingAndUpdate();
inline void rebaseGameTimeScale();  // boot/game_loop.h, 0x4010BB58

// Exact port of ChangeGameAnimeTimeScaleRatio (RETAIL GAMECORE 0x4010BFE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B7B0 -- the immediate change re-stamps the clocks inline at the retail scale
// UPGRADED: mods -- ChangeGameAnimeTimeScaleRatio is hookable
inline void ChangeGameAnimeTimeScaleRatio(float target, float transitionTime) {
    AOM_MOD_HOOK(ChangeGameAnimeTimeScaleRatio, target, transitionTime);
    auto* const gv = gcGlobal();                   // s0 = gcGlobalVar
    gv->targetGameAnimeTimeScaleRatio = target;    // 4010c008
    gv->gameAnimeTimeScaleSpeed = transitionTime;  // 4010c010 (delay)
    if (transitionTime != 0.0f) {                  // 4010bff8 / c00c bc1f
        return;
    }
    const int32_t gameScale = static_cast<int32_t>(gv->gameTimeScaleRatio * 256.0f);             // 4010c014..40
    gv->currentGameAnimeTimeScaleRatio = target;                                                 // 4010c034
    gv->animeTickOffset = gv->animeTick + gv->animeTickOffset;                                   // 4010c020..38
    const uint64_t game = gv->curTick * static_cast<uint64_t>(static_cast<int64_t>(gameScale));  // 4010c044 __muldi3
    const uint64_t anime = (game >> 8) * static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(
                                             gv->currentGameAnimeTimeScaleRatio * 256.0f)));  // 4010c060 __muldi3
    gv->animeTick = 0;                                                                        // 4010c068
    gv->animeTickBase = anime >> 8;                                                           // 4010c070
}

// Exact port of ChangeGameTimeScale (RETAIL GAMECORE 0x4010BF30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B5B8 -- stores the power at +0x198 and tail-calls the shared rebase, which no longer reads it
// UPGRADED: mods -- ChangeGameTimeScale is hookable
inline void ChangeGameTimeScale(std::int32_t power) {
    AOM_MOD_HOOK(ChangeGameTimeScale, power);
    gcGlobal()->gameTimeScale = power;  // 4010bf3c gcGlobalVar+0x198
    rebaseGameTimeScale();              // 4010bf44 j 0x4010BB58
}

// Exact port of ChangeGameTimeScaleRatio (RETAIL GAMECORE 0x4010BF50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B678 -- stores the ratio at +0x19C and tail-calls the shared rebase
// UPGRADED: mods -- ChangeGameTimeScaleRatio is hookable
inline void ChangeGameTimeScaleRatio(float ratio) {
    AOM_MOD_HOOK(ChangeGameTimeScaleRatio, ratio);
    gcGlobal()->gameTimeScaleRatio = ratio;  // 4010bf5c gcGlobalVar+0x19C
    rebaseGameTimeScale();                   // 4010bf64 j 0x4010BB58
}

}  // namespace gamecore
