#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// g_ainParticleTextureStore entry, 12 bytes: init_particle_manager walks 40 of them.
struct AinParticleTexture {
    std::uint32_t unused_name;  // the texture params' name word, g_sPtclNullName when free; written, never read
    std::uint32_t refCount;  // guess
    std::uint32_t texId;     // guess
};

static_assert(sizeof(AinParticleTexture) == 0xC);
static_assert(offsetof(AinParticleTexture, unused_name) == 0x00);
static_assert(offsetof(AinParticleTexture, refCount) == 0x04);
static_assert(offsetof(AinParticleTexture, texId) == 0x08);

}  // namespace manager
