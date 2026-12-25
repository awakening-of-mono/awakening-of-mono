#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// Exact port of SetCaptionPauseFlag (RETAIL GAMECORE 0x40111DB0)
// UPGRADED: mods -- SetCaptionPauseFlag is hookable
// MIPS: lui v0,0x4023; sw a0,-13876(v0); jr ra
// Stores pause flag value to retail global 0x4022c9cc
inline void SetCaptionPauseFlag(int32_t flag) {
    AOM_MOD_HOOK(SetCaptionPauseFlag, flag);
    captionPauseFlag() = flag;
}

// DisplayCaption(duration, textId, posY, layerId):
struct CaptionWork {
    int32_t textId;
    int32_t posY;
    int32_t priority;        // 0x50 = 80
    float adjustedDuration;  // duration - 0.5
    float fadeInTime;        // 0.25
    float fadeOutTime;       // 0.25
    int32_t layerId;
    int32_t reserved;  // 0
};

inline CaptionWork createCaptionWork(float duration, int32_t textId, int32_t posY, int32_t layerId) {
    CaptionWork w;
    w.textId = textId;
    w.posY = posY;
    w.priority = 0x50;
    w.adjustedDuration = (duration - 0.25f) - 0.25f;
    w.fadeInTime = 0.25f;
    w.fadeOutTime = 0.25f;
    w.layerId = layerId;
    w.reserved = 0;
    return w;
}

}  // namespace gamecore
