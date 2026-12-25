#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The particle step records particleStepGame/Fixed/Second; init_particle_manager clears them 0x10 apart and
// particleStepPtr selects one.
struct ParticleStep {  // guess
    float float00;
    float float04;
    float float08;
    std::int32_t int0C;
};

static_assert(sizeof(ParticleStep) == 0x10);
static_assert(offsetof(ParticleStep, float00) == 0x00);
static_assert(offsetof(ParticleStep, float04) == 0x04);
static_assert(offsetof(ParticleStep, float08) == 0x08);
static_assert(offsetof(ParticleStep, int0C) == 0x0C);

}  // namespace manager
