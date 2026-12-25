#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

// One of the two emitter pairs at +0x60 of the reaction work.
struct BossSearchCollisionEffectEmitter {  // guess
    std::uint32_t emitterId;               // guess
    std::uint32_t emitter;                 // guess
};
static_assert(offsetof(BossSearchCollisionEffectEmitter, emitterId) == 0x0);
static_assert(offsetof(BossSearchCollisionEffectEmitter, emitter) == 0x4);
static_assert(sizeof(BossSearchCollisionEffectEmitter) == 0x8);

// The sword-beam reaction work in .bss (cell::gamecore::scalarLerpChainWork).
struct BossSearchCollisionEffectWork {
    std::uint32_t active;  // guess
    float fade;            // guess
    float alpha;           // smoothEffectAlpha eases it toward fade  // guess
    float stamp;           // gameTime of the last unfinished ease  // guess
    ::manager::GeometryPointer hitGeometry;        // guess
    float effectPos[4];                            // guess
    BossSearchCollisionEffectEmitter emitters[2];  // guess
};
static_assert(offsetof(BossSearchCollisionEffectWork, active) == 0x00);
static_assert(offsetof(BossSearchCollisionEffectWork, fade) == 0x04);
static_assert(offsetof(BossSearchCollisionEffectWork, alpha) == 0x08);
static_assert(offsetof(BossSearchCollisionEffectWork, stamp) == 0x0C);
static_assert(offsetof(BossSearchCollisionEffectWork, hitGeometry) == 0x10);
static_assert(offsetof(BossSearchCollisionEffectWork, effectPos) == 0x50);
static_assert(offsetof(BossSearchCollisionEffectWork, emitters) == 0x60);

}  // namespace gamecore
