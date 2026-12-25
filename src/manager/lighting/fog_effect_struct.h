#pragma once

#include <cstddef>
#include <cstdint>

// A `_FogEffect` sheet record: SheetHeader::dataAdrs of the segment initFogEffect takes. Each member but enable is
// stored through the getFog* getter of its name; -1 leaves the fog cell as it is. Loaded data, no size.
namespace manager {

struct FogEffect {
    std::int32_t enable;  // guess
    float nearDist;
    float farDist;
    float nearRate;
    float farRate;
    std::int32_t colorR;
    std::int32_t colorG;
    std::int32_t colorB;
    std::int32_t offset;
};
static_assert(offsetof(FogEffect, enable) == 0x00);
static_assert(offsetof(FogEffect, nearDist) == 0x04);
static_assert(offsetof(FogEffect, farDist) == 0x08);
static_assert(offsetof(FogEffect, nearRate) == 0x0C);
static_assert(offsetof(FogEffect, farRate) == 0x10);
static_assert(offsetof(FogEffect, colorR) == 0x14);
static_assert(offsetof(FogEffect, colorG) == 0x18);
static_assert(offsetof(FogEffect, colorB) == 0x1C);
static_assert(offsetof(FogEffect, offset) == 0x20);

}  // namespace manager
