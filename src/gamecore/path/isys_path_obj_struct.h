#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "path_info_struct.h"

namespace gamecore {

// A row of the pathobject sheet (_PathObject, 0x10, no refs): loadObj passes it to initISysPathObj and takes
// the path group from +0xC.
struct PathObject {
    std::uint32_t unused_00;  // sheet data, never read
    std::uint32_t unused_04;  // sheet data, never read
    std::uint32_t pathData;   // initISysPathObj copies it to pathInfo38.pathData  // guess
    std::uint32_t group;      // guess
};
static_assert(offsetof(PathObject, unused_00) == 0x0);
static_assert(offsetof(PathObject, unused_04) == 0x4);
static_assert(offsetof(PathObject, pathData) == 0x8);
static_assert(offsetof(PathObject, group) == 0xC);
static_assert(sizeof(PathObject) == 0x10);

// The kind-0x1C isys object loadObj's _PathObject branch creates with base size 96; updatePathInfo copies the
// nine words from +0x38 into a PathAreaInfo.
struct ISysPathObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    float pathOffset[4];       // guess
    std::uint32_t group;       // guess
    std::uint32_t pathObjDef;  // guess
    PathAreaInfo pathInfo38;
    std::int32_t hostArea;  // PC only, padding on the PS2: the square whose stage laid it out, -1 none (loadObj)
};
static_assert(offsetof(ISysPathObj, header) == 0x0);
static_assert(offsetof(ISysPathObj, pathOffset) == 0x20);
static_assert(offsetof(ISysPathObj, group) == 0x30);
static_assert(offsetof(ISysPathObj, pathObjDef) == 0x34);
static_assert(offsetof(ISysPathObj, pathInfo38) == 0x38);
static_assert(offsetof(ISysPathObj, pathInfo38.pointDataHeader) == 0x3C);
static_assert(offsetof(ISysPathObj, pathInfo38.layoutDataHeader) == 0x58);
static_assert(offsetof(ISysPathObj, hostArea) == 0x5C);
static_assert(sizeof(ISysPathObj) == 0x60);

}  // namespace gamecore
