#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A `_StageData` record (csv "stage", 0x14, refs 4 and 8): what gcGetStageData returns.
struct StageData {
    std::uint32_t name;                         // the stage name string  // guess
    ::kernel::ps2mem::BackRef<void> layoutRef;  // guess
    ::kernel::ps2mem::BackRef<void> unused_08;  // written (sheet data), never read
    std::uint32_t loadBlockFlag;  // game flag id; set blocks the load  // guess
    std::uint16_t refCount;  // kept by addStageSlotRefByIndex / releaseStageSlotRefByIndex  // guess
    std::uint8_t pad12[0x2];
};
static_assert(offsetof(StageData, name) == 0x0);
static_assert(offsetof(StageData, layoutRef) == 0x4);
static_assert(offsetof(StageData, unused_08) == 0x8);
static_assert(offsetof(StageData, loadBlockFlag) == 0xC);
static_assert(offsetof(StageData, refCount) == 0x10);
static_assert(sizeof(StageData) == 0x14);

}  // namespace gamecore
