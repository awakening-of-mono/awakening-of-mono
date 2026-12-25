#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A packed stage segment id (initiateStageLoad's argument): bits 0..4 a signed slot in the area (read as
// `(id << 27) >> 27`), 5..14 the area's row in the _WorldLayout table, 15..28 the stage index.
inline constexpr std::int32_t kStageSegSlotMask = 0x1F;
inline constexpr int kStageSegAreaShift = 5;
inline constexpr std::int32_t kStageSegAreaMask = 0x3FF;
inline constexpr int kStageSegStageShift = 15;
inline constexpr std::int32_t kStageSegStageMask = 0x3FFF;

// The record g_stageManagerState points at: the world's area grid. stagemanager_init resolves it from a
// sheet back-reference and its +0x30 reference to the _WorldLayout table (stride 0x9C, g_stageLayoutData).
struct StageLayoutInfo {
    uint32_t alignParam;  // stagemanager_GetStageAlignParam's result  // guess
    uint8_t pad04[0x10];
    float cellW;  // +0x14
    float cellH;  // +0x18
    uint8_t pad1C[0x14];
    ::kernel::ps2mem::BackRef<void> worldLayoutRef;  // guess
    int32_t areasPerRow;                             // +0x34
    int32_t totalRows;                               // +0x38
};
static_assert(offsetof(StageLayoutInfo, alignParam) == 0x0);
static_assert(offsetof(StageLayoutInfo, pad04) == 0x4);
static_assert(offsetof(StageLayoutInfo, cellW) == 0x14);
static_assert(offsetof(StageLayoutInfo, cellH) == 0x18);
static_assert(offsetof(StageLayoutInfo, pad1C) == 0x1C);
static_assert(offsetof(StageLayoutInfo, worldLayoutRef) == 0x30);
static_assert(offsetof(StageLayoutInfo, areasPerRow) == 0x34);
static_assert(offsetof(StageLayoutInfo, totalRows) == 0x38);

}  // namespace gamecore
