#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 0x50-byte record the particle batch builds at sp+0x20 for each shape particle and hands to
// matrixTransformAndRender4x4.
struct ParticleShapeDraw {
    float pos[3];
    float size;
    float color[4];  // clamped to [0, 1]
    std::uint8_t pad20[0x10];
    float orientDir[4];
    float angle;
    std::uint8_t pad44[0xC];
};
static_assert(offsetof(ParticleShapeDraw, pos) == 0x0);
static_assert(offsetof(ParticleShapeDraw, size) == 0xC);
static_assert(offsetof(ParticleShapeDraw, color) == 0x10);
static_assert(offsetof(ParticleShapeDraw, orientDir) == 0x30);
static_assert(offsetof(ParticleShapeDraw, angle) == 0x40);
static_assert(sizeof(ParticleShapeDraw) == 0x50);

}  // namespace manager
