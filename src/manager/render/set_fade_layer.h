#pragma once

#include <cstdint>

namespace manager {

// Exact port of setFadeLayer (RETAIL MANAGER 0x40210800)
// UPGRADED: mods -- setFadeLayer is hookable
inline void setFadeLayer(int32_t layer) {
    AOM_MOD_HOOK(setFadeLayer, layer);
    fadeLayer() = layer;  // 40210808 sw a0,-26384(v0)
}

}  // namespace manager
