#pragma once

#include <cstdint>

namespace manager {

// Exact port of rintf (PREVIEW MANAGER 0x402e6398):
// UPGRADED: mods -- rintf is hookable
inline float rintf(float x) {
    AOM_MOD_HOOK(rintf, x);
    return std::rintf(x);
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
