#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

// The damage list at cell::gamecore::effectDamageWorkArea: effectSetDamageWork keeps the ten largest hits,
// sorted ascending, each with its hit geometry pointer.
struct EffectDamageWork {
    ::manager::GeometryPointer hits[10];  // guess
    float values[10];                     // guess
    std::int32_t count;                   // guess
    std::uint8_t pad2AC[0x4];
    ::manager::GeometryPointer lastHit;  // guess
};
static_assert(offsetof(EffectDamageWork, hits) == 0x0);
static_assert(offsetof(EffectDamageWork, values) == 0x280);
static_assert(offsetof(EffectDamageWork, count) == 0x2A8);
static_assert(offsetof(EffectDamageWork, lastHit) == 0x2B0);
static_assert(sizeof(EffectDamageWork) == 0x2F0);

}  // namespace gamecore
