#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the seamlesscommonlayout sheet (_SeamlessCommonLayout, 0xC, one ref at 0): initSeamlessCommonLayout calls
// initFunc on each row and keeps the stage it returns; deleteSeamlessCommonLayout unloads it and stores -1.
struct SeamlessCommonLayout {
    ::kernel::ps2mem::BackRef<void> stageRef;  // guess
    std::int32_t stageNumber;                  // guess
    std::uint32_t initFunc;                    // guess
};
static_assert(offsetof(SeamlessCommonLayout, stageRef) == 0x0);
static_assert(offsetof(SeamlessCommonLayout, stageNumber) == 0x4);
static_assert(offsetof(SeamlessCommonLayout, initFunc) == 0x8);
static_assert(sizeof(SeamlessCommonLayout) == 0xC);

}  // namespace gamecore
