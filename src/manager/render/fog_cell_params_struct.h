#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// fogTargetParams and fogCurrentParams: one 0x28-byte record each, copied whole by setFogImmediate
// (memcpy 40) and with five ldr/sdr doublewords in retail.
struct FogCellParams {
    std::int32_t mode;
    float nearDist;
    float farDist;
    float nearRate;
    float farRate;
    float rate;
    std::int32_t offset;
    std::int32_t colorR;
    std::int32_t colorG;
    std::int32_t colorB;
};
static_assert(offsetof(FogCellParams, mode) == 0x0);
static_assert(offsetof(FogCellParams, nearDist) == 0x4);
static_assert(offsetof(FogCellParams, farDist) == 0x8);
static_assert(offsetof(FogCellParams, nearRate) == 0xC);
static_assert(offsetof(FogCellParams, farRate) == 0x10);
static_assert(offsetof(FogCellParams, rate) == 0x14);
static_assert(offsetof(FogCellParams, offset) == 0x18);
static_assert(offsetof(FogCellParams, colorR) == 0x1C);
static_assert(offsetof(FogCellParams, colorG) == 0x20);
static_assert(offsetof(FogCellParams, colorB) == 0x24);
static_assert(sizeof(FogCellParams) == 0x28);

}  // namespace manager
