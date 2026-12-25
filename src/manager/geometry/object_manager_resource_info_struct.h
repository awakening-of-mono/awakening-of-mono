#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The block InitObjectManagerResourceInfo stores the address of. Every word is an isys group. No size.
struct ObjectManagerResourceInfo {
    std::int32_t moduleObjGroup;  // guess
    std::int32_t modelObjGroup;   // guess
    std::int32_t defObjGroup;     // guess
    std::int32_t layoutObjGroup;
    std::int32_t layoutDispObjGroup;
    std::int32_t ambientLightObjGroup;
    std::int32_t chainGroup;  // guess
    // initLayoutObj forms the base +0x1C (40283304) and adds the 16 sheet flags' groups at +4+i*4; nothing
    // in retail touches [0].
    std::int32_t flagGroups[17];       // guess
    std::int32_t characterTypeGroups;  // guess
};
static_assert(offsetof(ObjectManagerResourceInfo, moduleObjGroup) == 0x0);
static_assert(offsetof(ObjectManagerResourceInfo, modelObjGroup) == 0x4);
static_assert(offsetof(ObjectManagerResourceInfo, defObjGroup) == 0x8);
static_assert(offsetof(ObjectManagerResourceInfo, layoutObjGroup) == 0xC);
static_assert(offsetof(ObjectManagerResourceInfo, layoutDispObjGroup) == 0x10);
static_assert(offsetof(ObjectManagerResourceInfo, ambientLightObjGroup) == 0x14);
static_assert(offsetof(ObjectManagerResourceInfo, chainGroup) == 0x18);
static_assert(offsetof(ObjectManagerResourceInfo, flagGroups) == 0x1C);
static_assert(offsetof(ObjectManagerResourceInfo, characterTypeGroups) == 0x60);

}  // namespace manager
