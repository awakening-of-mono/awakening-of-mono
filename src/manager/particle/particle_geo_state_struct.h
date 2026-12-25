#pragma once

#include <cstddef>
#include <cstdint>

// The state block updateParticleGeo reads through its a2 slot, and updateParticleDissolveGeo at +0x40.
namespace manager {

struct ParticleGeoStateRec {
    float localPos[4];   // guess
    float localQuat[4];  // guess
    std::int8_t runGeoCallback;  // guess
    std::int8_t visible;  // guess
    std::uint8_t pad22[0xE];
    std::uint32_t parentFollowMode;  // guess
    std::uint8_t pad34[0xC];
    float blendRatio;  // guess
};
static_assert(offsetof(ParticleGeoStateRec, localPos) == 0x00);
static_assert(offsetof(ParticleGeoStateRec, localQuat) == 0x10);
static_assert(offsetof(ParticleGeoStateRec, runGeoCallback) == 0x20);
static_assert(offsetof(ParticleGeoStateRec, visible) == 0x21);
static_assert(offsetof(ParticleGeoStateRec, parentFollowMode) == 0x30);
static_assert(offsetof(ParticleGeoStateRec, blendRatio) == 0x40);

}  // namespace manager
