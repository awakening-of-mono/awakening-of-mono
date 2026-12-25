#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// g_ainParticleSegment entry: the retail XFF symbol is 0x320 bytes, init_particle_manager walks 50 of 16.
struct AinParticleSegment {
    std::uint32_t name;          // guess
    std::uint32_t descriptor;    // guess
    std::uint32_t emitterCount;  // guess
    std::uint32_t emitters;      // guess
};

static_assert(sizeof(AinParticleSegment) == 0x10);
static_assert(offsetof(AinParticleSegment, name) == 0x00);
static_assert(offsetof(AinParticleSegment, descriptor) == 0x04);
static_assert(offsetof(AinParticleSegment, emitterCount) == 0x08);
static_assert(offsetof(AinParticleSegment, emitters) == 0x0C);

}  // namespace manager
