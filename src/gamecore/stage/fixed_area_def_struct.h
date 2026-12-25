#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the fixedarea_def sheet (_FixedAreaDef, 0x14, one ref at +4): buildTileDataStruct turns each row
// into a LoadAreaGroupData and copies the _FixedAreaGroupDef rows groupRef names into its rectangles.
struct FixedAreaDef {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> groupRef;  // guess
    std::int32_t tileType;                     // guess
    std::int32_t highModelDispDist;            // guess; copied to LoadAreaGroupData::highModelDispDist
    std::int32_t middleModelDispDist;          // guess; copied to LoadAreaGroupData::middleModelDispDist
};
static_assert(offsetof(FixedAreaDef, pad00) == 0x0);
static_assert(offsetof(FixedAreaDef, groupRef) == 0x4);
static_assert(offsetof(FixedAreaDef, tileType) == 0x8);
static_assert(offsetof(FixedAreaDef, highModelDispDist) == 0xC);
static_assert(offsetof(FixedAreaDef, middleModelDispDist) == 0x10);
static_assert(sizeof(FixedAreaDef) == 0x14);

// A row of the fixedareagroup_def sheet (_FixedAreaGroupDef, 0x18): one rectangle buildTileDataStruct copies into an
// AreaGroupRect. The binary reads x, z, width and depth as halfwords (lhu at 0x4011FA08..0x4011FA40).
struct FixedAreaGroupDef {
    std::uint8_t unused_00[0x4];
    std::int16_t x;
    std::uint8_t unused_06[0x2];
    std::int16_t z;
    std::uint8_t unused_0a[0x2];
    std::int16_t width;
    std::uint8_t unused_0e[0x2];
    std::int16_t depth;
    std::uint8_t unused_12[0x2];
    std::int32_t seesOutside;
};
static_assert(offsetof(FixedAreaGroupDef, x) == 0x4);
static_assert(offsetof(FixedAreaGroupDef, z) == 0x8);
static_assert(offsetof(FixedAreaGroupDef, width) == 0xC);
static_assert(offsetof(FixedAreaGroupDef, depth) == 0x10);
static_assert(offsetof(FixedAreaGroupDef, seesOutside) == 0x14);
static_assert(sizeof(FixedAreaGroupDef) == 0x18);

// A row of the loadarea_def sheet (_LoadAreaDef, 0x14): createTileInfoType5 turns each into a type-5
// LoadAreaGroupData on its chip (cellZ counted from the far edge) and copies the _LoadAreaGroupDef rows groupRef names.
struct LoadAreaDef {
    std::int32_t cellX;
    std::int32_t cellZ;
    std::int32_t highModelDispDist;    // copied to LoadAreaGroupData::highModelDispDist
    std::int32_t middleModelDispDist;  // copied to LoadAreaGroupData::middleModelDispDist
    ::kernel::ps2mem::BackRef<void> groupRef;
};
static_assert(offsetof(LoadAreaDef, cellZ) == 0x4);
static_assert(offsetof(LoadAreaDef, highModelDispDist) == 0x8);
static_assert(offsetof(LoadAreaDef, middleModelDispDist) == 0xC);
static_assert(offsetof(LoadAreaDef, groupRef) == 0x10);
static_assert(sizeof(LoadAreaDef) == 0x14);

// A row of the loadareagroup_def sheet (_LoadAreaGroupDef, 0xC), read as halfwords (lhu at 0x4011FD88..0x4011FDA8).
struct LoadAreaGroupDef {
    std::int16_t x;
    std::uint8_t unused_02[0x2];
    std::int16_t z;
    std::uint8_t unused_06[0x2];
    std::int16_t width;
    std::uint8_t unused_0a[0x2];
};
static_assert(offsetof(LoadAreaGroupDef, z) == 0x4);
static_assert(offsetof(LoadAreaGroupDef, width) == 0x8);
static_assert(sizeof(LoadAreaGroupDef) == 0xC);

}  // namespace gamecore
