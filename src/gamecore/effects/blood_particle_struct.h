#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One entry of the particle block effect_blood_init allocates (particleCount * 0x30).
struct BloodParticle {
    uint8_t color[16];       // RGBA, vec4f
    uint8_t colorDelta[16];  // per-frame step, vec4f
    int32_t lifetime;        // frames
    uint32_t texturePtr;     // 0 when inactive
    uint8_t padding[8];
};
static_assert(offsetof(BloodParticle, color) == 0x0);
static_assert(offsetof(BloodParticle, colorDelta) == 0x10);
static_assert(offsetof(BloodParticle, lifetime) == 0x20);
static_assert(offsetof(BloodParticle, texturePtr) == 0x24);
static_assert(sizeof(BloodParticle) == 0x30);

}  // namespace gamecore
