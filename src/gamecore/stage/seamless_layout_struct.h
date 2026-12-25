#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// One of the four _StageData slots of a seamlesslayout row: the ref and a word whose bit 0
// loadStageSegments4Slot sets once the slot's script object is created and the unload clears.
struct SeamlessLayoutStageSlot {
    ::kernel::ps2mem::BackRef<void> stageRef;  // guess
    std::uint32_t flags;                       // guess
};
static_assert(offsetof(SeamlessLayoutStageSlot, stageRef) == 0x0);
static_assert(offsetof(SeamlessLayoutStageSlot, flags) == 0x4);
static_assert(sizeof(SeamlessLayoutStageSlot) == 0x8);

// A row of the seamlesslayout sheet (_SeamlessLayout, 0x3C; refs 0, 8, 0xC, 0x10, 0x14, 0x1C, 0x24,
// 0x2C, 0x34, 0x38). The chip record's variation slot names the sheet; (packed id & 0x1F) picks the row.
struct SeamlessLayout {
    ::kernel::ps2mem::BackRef<void> ref00;
    std::uint32_t flags;  // bit 0 set: the segment unload waits a script frame and retries // guess
    ::kernel::ps2mem::BackRef<void> segmentRef[3];  // guess
    SeamlessLayoutStageSlot stageSlot[4];           // guess
    ::kernel::ps2mem::BackRef<void> ref34;
    ::kernel::ps2mem::BackRef<void> ref38;
};
static_assert(offsetof(SeamlessLayout, ref00) == 0x0);
static_assert(offsetof(SeamlessLayout, flags) == 0x4);
static_assert(offsetof(SeamlessLayout, segmentRef) == 0x8);
static_assert(offsetof(SeamlessLayout, stageSlot) == 0x14);
static_assert(offsetof(SeamlessLayout, ref34) == 0x34);
static_assert(offsetof(SeamlessLayout, ref38) == 0x38);
static_assert(sizeof(SeamlessLayout) == 0x3C);

}  // namespace gamecore
