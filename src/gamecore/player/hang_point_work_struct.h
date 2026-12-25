#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

// What player_updateAttrStatusAndFindHangPosWithFallDown fills at PlayerWork +0x1AC0.
struct HangPointWork {           // guess
    std::uint32_t groundLinked;  // 1 while groundGeometry is linked into the ground's vColLinks  // guess
    std::uint8_t pad04[0xC];
    ::manager::GeometryPointer groundGeometry;  // copied from the layout class geometry pointer  // guess
    std::uint8_t groundLink[0x10];              // the two-way link node added to LayoutClass::vColLinks  // guess
    std::uint32_t gripFlags;                    // bit 0 edge grip, bit 1 hand grip  // guess
    std::uint8_t pad64[0xC];
    ::manager::GeometryPointer wallGeometry;  // the hang-ray wall hit  // guess
    ::manager::GeometryPointer gripGeometry;  // the hang-ray grip hit  // guess
};
static_assert(offsetof(HangPointWork, groundLinked) == 0x0);
static_assert(offsetof(HangPointWork, groundGeometry) == 0x10);
static_assert(offsetof(HangPointWork, groundLink) == 0x50);
static_assert(offsetof(HangPointWork, gripFlags) == 0x60);
static_assert(offsetof(HangPointWork, wallGeometry) == 0x70);
static_assert(offsetof(HangPointWork, gripGeometry) == 0xB0);
static_assert(sizeof(HangPointWork) == 0xF0);

}  // namespace gamecore
