#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the horse_movectrl sheet (_HorseMoveData, 0x44, refs at 4..0xC, 0x14..0x24, 0x38..0x40):
// createHorseCtrlWork copies it into HorseCtrlWork. Names follow the HorseCtrlWork fields each one feeds.
struct HorseMoveData {
    float rotationLimitDeg;                               // guess
    ::kernel::ps2mem::BackRef<void> limitMode1Def;        // guess
    ::kernel::ps2mem::BackRef<void> limitMode2Def;        // guess
    ::kernel::ps2mem::BackRef<void> limitMode3Def;        // guess
    float pathReachRadius;                                // guess
    ::kernel::ps2mem::BackRef<void> stopCtrlMode;         // _setStopCtrlModeBaseMoveWork's record  // guess
    ::kernel::ps2mem::BackRef<void> fastTurnMode;         // guess
    ::kernel::ps2mem::BackRef<void> unusedRef1C;          // feeds HorseCtrlWork::unused_94  // guess
    ::kernel::ps2mem::BackRef<void> wallStopMode0;        // guess
    ::kernel::ps2mem::BackRef<void> wallStopMode1;        // guess
    float estimateScale;                                  // guess
    float stopEstimateAngle;                              // guess
    float moveEstimateTime;                               // guess
    float moveEstimateAngle;                              // guess
    ::kernel::ps2mem::BackRef<void> moveMotion;           // analyzeMotionProperty's motion  // guess
    ::kernel::ps2mem::BackRef<void> surfaceNormalMotion;  // guess
    ::kernel::ps2mem::BackRef<void> unusedRef40;          // feeds HorseCtrlWork::unused_B4  // guess
};
static_assert(offsetof(HorseMoveData, rotationLimitDeg) == 0x00);
static_assert(offsetof(HorseMoveData, limitMode1Def) == 0x04);
static_assert(offsetof(HorseMoveData, limitMode2Def) == 0x08);
static_assert(offsetof(HorseMoveData, limitMode3Def) == 0x0C);
static_assert(offsetof(HorseMoveData, pathReachRadius) == 0x10);
static_assert(offsetof(HorseMoveData, stopCtrlMode) == 0x14);
static_assert(offsetof(HorseMoveData, fastTurnMode) == 0x18);
static_assert(offsetof(HorseMoveData, unusedRef1C) == 0x1C);
static_assert(offsetof(HorseMoveData, wallStopMode0) == 0x20);
static_assert(offsetof(HorseMoveData, wallStopMode1) == 0x24);
static_assert(offsetof(HorseMoveData, estimateScale) == 0x28);
static_assert(offsetof(HorseMoveData, stopEstimateAngle) == 0x2C);
static_assert(offsetof(HorseMoveData, moveEstimateTime) == 0x30);
static_assert(offsetof(HorseMoveData, moveEstimateAngle) == 0x34);
static_assert(offsetof(HorseMoveData, moveMotion) == 0x38);
static_assert(offsetof(HorseMoveData, surfaceNormalMotion) == 0x3C);
static_assert(offsetof(HorseMoveData, unusedRef40) == 0x40);
static_assert(sizeof(HorseMoveData) == 0x44);

}  // namespace gamecore
