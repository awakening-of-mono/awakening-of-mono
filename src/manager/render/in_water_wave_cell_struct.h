#pragma once

#include <cstddef>

namespace manager {

// One cell of the wave grid inWaterEffectInit allocates at inWaterEffectBuffer (4620 bytes): (W/64 + 1) x (H/32 + 1)
// cells, index row * (W/64 + 1) + col. fontRenderClipCheck steps the phases and sends s/t as the vertex's ST.
struct InWaterWaveCell {
    float s;
    float t;
    float amplitude;
    float speedX;
    float speedY;
    float phaseX;
    float phaseY;
};
static_assert(offsetof(InWaterWaveCell, s) == 0x0);
static_assert(offsetof(InWaterWaveCell, t) == 0x4);
static_assert(offsetof(InWaterWaveCell, amplitude) == 0x8);
static_assert(offsetof(InWaterWaveCell, speedX) == 0xC);
static_assert(offsetof(InWaterWaveCell, speedY) == 0x10);
static_assert(offsetof(InWaterWaveCell, phaseX) == 0x14);
static_assert(offsetof(InWaterWaveCell, phaseY) == 0x18);
static_assert(sizeof(InWaterWaveCell) == 28);

}  // namespace manager
