#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

// The 0xD0-byte record bossWeakPointHitDetection and checkBossWeakPointHit fill (updateWeakpointEffectDisplay builds
// it on its frame): the probe point, the best hit so far and the weak point it found.
struct WeakPointHitRecord {  // guess
    float origin[4];         // guess
    float hitDist;           // guess
    std::int32_t hitFlag;    // guess
    float planeDot;          // guess
    float scale;             // guess
    std::uint64_t attr;      // guess
    std::int32_t partIndex;  // guess
    std::uint8_t pad2C[0x4];
    std::uint32_t isTrigger;             // guess
    std::int32_t kind;                   // guess
    float lightRangeScale;               // BossPartsDamage::lightRangeScale  // guess
    float lightIntensityScale;           // BossPartsDamage::lightIntensityScale  // guess
    ::manager::GeometryPointer hitGeom;  // guess
    float surfBoundary[4];               // computeCollisionLerp: GetCollisionDBSurfBoundary of collisionWords  // guess
    std::uint32_t collisionWords[2];     // the collision data's first two words  // guess
    std::uint8_t pad98[0x18];
    float refDir[4];  // bossWeakPointHitDetection's cone axis  // guess
    float bestDot;    // guess
    std::uint8_t padC4[0xC];
};
static_assert(offsetof(WeakPointHitRecord, origin) == 0x00);
static_assert(offsetof(WeakPointHitRecord, hitDist) == 0x10);
static_assert(offsetof(WeakPointHitRecord, hitFlag) == 0x14);
static_assert(offsetof(WeakPointHitRecord, planeDot) == 0x18);
static_assert(offsetof(WeakPointHitRecord, scale) == 0x1C);
static_assert(offsetof(WeakPointHitRecord, attr) == 0x20);
static_assert(offsetof(WeakPointHitRecord, partIndex) == 0x28);
static_assert(offsetof(WeakPointHitRecord, isTrigger) == 0x30);
static_assert(offsetof(WeakPointHitRecord, kind) == 0x34);
static_assert(offsetof(WeakPointHitRecord, lightRangeScale) == 0x38);
static_assert(offsetof(WeakPointHitRecord, lightIntensityScale) == 0x3C);
static_assert(offsetof(WeakPointHitRecord, hitGeom) == 0x40);
static_assert(offsetof(WeakPointHitRecord, surfBoundary) == 0x80);
static_assert(offsetof(WeakPointHitRecord, collisionWords) == 0x90);
static_assert(offsetof(WeakPointHitRecord, refDir) == 0xB0);
static_assert(offsetof(WeakPointHitRecord, bestDot) == 0xC0);
static_assert(sizeof(WeakPointHitRecord) == 0xD0);

// What boot_weakpoint_effect and boot_weakpoint_hit_effect read through their argument: both binary callers pass
// &rec->isTrigger, so this is WeakPointHitRecord +0x30..+0x7F seen from that field.
struct WeakPointEffectParams {
    std::uint32_t isTrigger;             // guess
    std::int32_t kind;                   // guess
    float lightRangeScale;               // guess
    float lightIntensityScale;           // guess
    ::manager::GeometryPointer hitGeom;  // guess
};
static_assert(offsetof(WeakPointEffectParams, kind) ==
              offsetof(WeakPointHitRecord, kind) - offsetof(WeakPointHitRecord, isTrigger));
static_assert(offsetof(WeakPointEffectParams, lightRangeScale) ==
              offsetof(WeakPointHitRecord, lightRangeScale) - offsetof(WeakPointHitRecord, isTrigger));
static_assert(offsetof(WeakPointEffectParams, lightIntensityScale) ==
              offsetof(WeakPointHitRecord, lightIntensityScale) - offsetof(WeakPointHitRecord, isTrigger));
static_assert(offsetof(WeakPointEffectParams, hitGeom) ==
              offsetof(WeakPointHitRecord, hitGeom) - offsetof(WeakPointHitRecord, isTrigger));
static_assert(sizeof(WeakPointEffectParams) == 0x50);

}  // namespace gamecore
