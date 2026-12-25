#pragma once

#include <cstdint>

// Exact port of getValueInterp (PREVIEW GAMECORE 0x401EE7E8):
// UPGRADED: mods -- getValueInterp is hookable
inline float getValueInterp(float fromValue, float toValue, float total, float current) {
    AOM_MOD_HOOK(getValueInterp, fromValue, toValue, total, current);
    float ratio = ::manager::getRatioFromInterp(total, current);
    return toValue * ratio + fromValue * (1.0f - ratio);
}
