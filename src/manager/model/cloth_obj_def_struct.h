#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A `_ClothObjDef` record (csv clothobj_def, 0x20). Only +8 is read: the resource word initClothObjResource returns,
// as initAnimationObjResource returns AnimObjDef::resourceObj.
struct ClothObjDef {
    std::uint8_t pad00[0x8];
    std::int32_t resourceObj;
    std::uint8_t pad0C[0x14];
};
static_assert(offsetof(ClothObjDef, resourceObj) == 0x8);
static_assert(sizeof(ClothObjDef) == 0x20);

}  // namespace manager
