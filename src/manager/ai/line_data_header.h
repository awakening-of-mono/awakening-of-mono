#pragma once

#include <cstdint>
#include "../../gamecore/path/user_path_work_struct.h"

namespace manager {

// Exact port of getLineDataHeader (PREVIEW MANAGER 0x402e3c68):
//   Loads offset from param+12, returns param+offset if offset != 0, else nullptr.
struct PathData;
uint8_t*
getLineDataHeader(PathData* param);

// Exact port of getPointData (PREVIEW MANAGER 0x402e3c80):
//   Array accessor with 48-byte (0x30) elements.
//   Returns pointer to array[index] (element base at +16), nullptr if out of bounds.
uint8_t* getPointData(uint8_t* array,
                      int32_t index);

// Exact port of getConnectLineArray (PREVIEW MANAGER 0x402e3cc0):
// UPGRADED: mods -- getConnectLineArray is hookable
//   Array accessor with 48-byte elements + validation.
//   Checks element flags at +0x10 and loads offset at +0x14.
//   Returns array + element_offset, or nullptr if any check fails.
inline uint8_t* getConnectLineArray(uint8_t* array, int32_t index) {
    AOM_MOD_HOOK(getConnectLineArray, array, index);
    if (array == nullptr)
        return nullptr;
    if (index < 0)
        return nullptr;

    int32_t count = *reinterpret_cast<int32_t*>(array);
    if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(count))
        return nullptr;

    // Element offset = index * 48 = (index * 2 + index) << 4
    int32_t offset = (index << 1) + index;
    offset <<= 4;
    uint8_t* element = array + offset + 16;

    // Validate element flag at +0x10
    uint32_t flag = reinterpret_cast<const ::gamecore::UserPathPointData*>(element)->connectLineCount;
    if (flag == 0)
        return nullptr;

    // Load offset at +0x14 and return array + offset
    int32_t elementOffset = reinterpret_cast<const ::gamecore::UserPathPointData*>(element)->connectLineOffset;
    return array + elementOffset;
}

}  // namespace manager
