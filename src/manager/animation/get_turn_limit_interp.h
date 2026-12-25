#pragma once

#include <cstdint>

namespace manager {

// Exact port of getTurnLimitInterp (PREVIEW MANAGER 0x402535F0):
// UPGRADED: mods -- getTurnLimitInterp is hookable
inline float getTurnLimitInterp(float start, float target, float duration, float elapsed) {
    AOM_MOD_HOOK(getTurnLimitInterp, start, target, duration, elapsed);
    if (0.0009999999f < duration) {
        float t = ::vu0::ps2_div(elapsed, duration);
        if (1.0f < t)
            t = 1.0f;
        target = target * t + start * (1.0f - t);
    }
    return target;
}

// Exact port of getRatioFromInterp (PREVIEW MANAGER 0x40253650):
// UPGRADED: mods -- getRatioFromInterp is hookable
inline float getRatioFromInterp(float total, float current) {
    AOM_MOD_HOOK(getRatioFromInterp, total, current);
    if (total <= 0.0009999999f)
        return 1.0f;
    float ratio = ::vu0::ps2_div(current, total);
    if (ratio > 1.0f)
        ratio = 1.0f;
    return ratio;
}

}  // namespace manager

#include "../character/character_class.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
