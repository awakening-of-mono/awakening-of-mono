#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The NSO shadow model the module object's word20 addresses (loadCdFiles -> shadowModelInit). dataAddr /
// dataSize become the address and quadword count of the DMA tag shadowModelInit builds; dmaPacket is that 32-byte packet.
// No size.
struct ShadowModel {
    std::uint8_t pad00[0x10];
    std::uint32_t dataAddr;  // guess
    std::int32_t dataSize;   // guess
    float shadowLength;
    std::uint32_t dmaPacket;  // guess
};
static_assert(offsetof(ShadowModel, dataAddr) == 0x10);
static_assert(offsetof(ShadowModel, dataSize) == 0x14);
static_assert(offsetof(ShadowModel, shadowLength) == 0x18);
static_assert(offsetof(ShadowModel, dmaPacket) == 0x1C);

// A `_ShadowObjDef` record (csv shadowobj_def, 0x10, no refs): the def loadCdNsoFile loads, preview type 116.
struct ShadowObjDef {
    std::uint8_t pad00[0x8];
    std::int32_t resourceObj;  // initShadowObjResource returns it, as initAnimationObjResource does AnimObjDef's
    float shadowLength;        // handed to shadowModelInit  // guess
};
static_assert(offsetof(ShadowObjDef, resourceObj) == 0x8);
static_assert(offsetof(ShadowObjDef, shadowLength) == 0xC);
static_assert(sizeof(ShadowObjDef) == 0x10);

}  // namespace manager
