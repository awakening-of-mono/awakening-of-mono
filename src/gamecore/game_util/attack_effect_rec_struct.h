#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One of the two attack-effect records at gAttackEffectWork (A: setrollup, B: startAttackEffect); the gauge
// draw (debugDrawIndexedGeometry / debugDrawVisualizationGeometry) runs while pulse is positive.
struct AttackEffectRec {  // guess
    std::int32_t active;  // guess
    float duration;       // spritestrbar: the pulse ends after this many seconds (SpriteBarWork::duration) // guess
    float amplitude;      // spritestrbar: the sine pulse peak (SpriteBarWork::amplitude) // guess
    float scale;      // guess
    float startTime;  // guess
    float pulse;      // guess
};
static_assert(offsetof(AttackEffectRec, active) == 0x0);
static_assert(offsetof(AttackEffectRec, duration) == 0x4);
static_assert(offsetof(AttackEffectRec, amplitude) == 0x8);
static_assert(offsetof(AttackEffectRec, scale) == 0xC);
static_assert(offsetof(AttackEffectRec, startTime) == 0x10);
static_assert(offsetof(AttackEffectRec, pulse) == 0x14);
static_assert(sizeof(AttackEffectRec) == 0x18);

}  // namespace gamecore
