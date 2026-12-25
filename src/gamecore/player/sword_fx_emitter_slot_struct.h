#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One of the eleven sword-light emitter slots at cell::gamecore::swordFxSpriteHandles (stride 8): GLOW, AURA, FLARE,
// then eight LINE slots. emitterId is what end_particle_emitter and set_npe_blend_ratio_particle_emitter take.
struct SwordFxEmitterSlot {   // guess
    std::uint32_t emitterId;  // guess
    std::uint32_t emitter;    // a ParticleEmitter  // guess
};
static_assert(offsetof(SwordFxEmitterSlot, emitterId) == 0x0);
static_assert(offsetof(SwordFxEmitterSlot, emitter) == 0x4);
static_assert(sizeof(SwordFxEmitterSlot) == 0x8);

}  // namespace gamecore
