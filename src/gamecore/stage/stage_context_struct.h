#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// The out-record of GetStageContext. Size: what the callee writes (the last store is the ZeroPoint quad at +0x30);
// every caller's frame holds it at sp+0 with ra at +0x40.
struct StageContext {
    char name[4];                              // the "%c%d" text, "--" before the early exits  // guess
    ::kernel::ps2mem::Ptr32<const float> pos;  // guess
    std::int32_t gridX;                        // guess
    std::int32_t gridZ;                        // guess
    std::int32_t chipWidth;                    // guess
    std::int32_t chipHeight;                   // guess
    std::int32_t chipX;                        // guess
    std::int32_t chipY;                        // guess
    std::int32_t chipIndex;                    // guess
    std::int32_t quadrant;                     // guess
    std::uint8_t pad28[0x8];
    float chipCenter[4];  // guess
};
static_assert(offsetof(StageContext, name) == 0x0);
static_assert(offsetof(StageContext, pos) == 0x4);
static_assert(offsetof(StageContext, gridX) == 0x8);
static_assert(offsetof(StageContext, gridZ) == 0xC);
static_assert(offsetof(StageContext, chipWidth) == 0x10);
static_assert(offsetof(StageContext, chipHeight) == 0x14);
static_assert(offsetof(StageContext, chipX) == 0x18);
static_assert(offsetof(StageContext, chipY) == 0x1C);
static_assert(offsetof(StageContext, chipIndex) == 0x20);
static_assert(offsetof(StageContext, quadrant) == 0x24);
static_assert(offsetof(StageContext, chipCenter) == 0x30);
static_assert(sizeof(StageContext) == 0x40);

// What the stageManagerState cell points at, as GetStageContext reads it. Offset names only.
struct StageManagerStateRec {
    std::uint8_t pad00[0x14];
    float chipWidth;   // guess
    float chipHeight;  // guess
    std::uint8_t pad1C[0x18];
    std::int32_t chipsX;  // guess
    std::int32_t chipsY;  // guess
    std::int32_t chipDivX;  // sub-cells per chip along x  // guess
    std::int32_t chipDivZ;  // sub-cells per chip along z  // guess
};
static_assert(offsetof(StageManagerStateRec, chipWidth) == 0x14);
static_assert(offsetof(StageManagerStateRec, chipHeight) == 0x18);
static_assert(offsetof(StageManagerStateRec, chipsX) == 0x34);
static_assert(offsetof(StageManagerStateRec, chipsY) == 0x38);
static_assert(offsetof(StageManagerStateRec, chipDivX) == 0x3C);
static_assert(offsetof(StageManagerStateRec, chipDivZ) == 0x40);

}  // namespace gamecore
