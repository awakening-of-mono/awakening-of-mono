#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the treelayout sheet (_TreeLayout, 0x10, ref at 8): one fruit tree. WorldLayout::treeLayoutRef points at
// an area's rows; drawWorldFruitMarkers places a marker at position + offset.
struct TreeLayout {
    std::uint16_t treeId;  // nico_checkTreeAllFruitsAlreadyTaken's argument  // guess
    std::int16_t posX;     // guess
    std::uint8_t pad04[0x2];
    std::int16_t posZ;                          // guess
    ::kernel::ps2mem::BackRef<void> markerTex;  // a TexListDef row  // guess
    std::int16_t offsetX;                       // guess
    std::int16_t offsetZ;                       // guess
};
static_assert(offsetof(TreeLayout, treeId) == 0x0);
static_assert(offsetof(TreeLayout, posX) == 0x2);
static_assert(offsetof(TreeLayout, posZ) == 0x6);
static_assert(offsetof(TreeLayout, markerTex) == 0x8);
static_assert(offsetof(TreeLayout, offsetX) == 0xC);
static_assert(offsetof(TreeLayout, offsetZ) == 0xE);
static_assert(sizeof(TreeLayout) == 0x10);

}  // namespace gamecore
