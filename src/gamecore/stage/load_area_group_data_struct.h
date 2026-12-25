#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

struct LoadAreaGroupData {
    std::int32_t tileType;  // guess
    std::int32_t cellX;     // guess
    std::int32_t cellZ;     // guess
    std::int32_t highModelDispDist;    // chips; zfog pair read by cameraGridTrackingLoop; guess
    std::int32_t middleModelDispDist;  // chips; guess
    std::int32_t rectCount;  // guess
    std::uint32_t rects;     // guess
    std::uint32_t rectElem;  // guess
    std::uint32_t next;
};
static_assert(sizeof(LoadAreaGroupData) == 0x24,
              "LoadAreaGroupData must match CreateLoadAreaGroupData's a1 (0x401211D8 = 0x24)");
static_assert(offsetof(LoadAreaGroupData, tileType) == 0x00, "LoadAreaGroupData +0x00");
static_assert(offsetof(LoadAreaGroupData, cellX) == 0x04, "LoadAreaGroupData +0x04");
static_assert(offsetof(LoadAreaGroupData, cellZ) == 0x08, "LoadAreaGroupData +0x08");
static_assert(offsetof(LoadAreaGroupData, highModelDispDist) == 0x0c, "LoadAreaGroupData +0x0c");
static_assert(offsetof(LoadAreaGroupData, middleModelDispDist) == 0x10, "LoadAreaGroupData +0x10");
static_assert(offsetof(LoadAreaGroupData, rectCount) == 0x14, "LoadAreaGroupData +0x14");
static_assert(offsetof(LoadAreaGroupData, rects) == 0x18, "LoadAreaGroupData +0x18");
static_assert(offsetof(LoadAreaGroupData, rectElem) == 0x1c, "LoadAreaGroupData +0x1c");
static_assert(offsetof(LoadAreaGroupData, next) == 0x20, "LoadAreaGroupData +0x20");

// One element of LoadAreaGroupData::rects for a rectangle group (buildTileDataStruct, `count * 0xc`): a grid rectangle
// and the word fillAreaGroupGridRect stores into each SeamlessStageChip::seesOutside it covers.
struct AreaGroupRect {         // guess
    std::int16_t x;            // guess
    std::int16_t z;            // guess
    std::int16_t width;        // guess
    std::int16_t depth;        // guess
    std::int32_t seesOutside;  // guess
};
static_assert(offsetof(AreaGroupRect, x) == 0x0);
static_assert(offsetof(AreaGroupRect, z) == 0x2);
static_assert(offsetof(AreaGroupRect, width) == 0x4);
static_assert(offsetof(AreaGroupRect, depth) == 0x6);
static_assert(offsetof(AreaGroupRect, seesOutside) == 0x8);
static_assert(sizeof(AreaGroupRect) == 0xC);

}  // namespace gamecore
