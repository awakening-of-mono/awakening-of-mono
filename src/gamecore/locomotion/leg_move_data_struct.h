#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the fastleg_movectrl sheet (_FastLegMoveData). The angles are degrees; createFastLegCtrlWork scales them
// to radians.
struct FastLegMoveData {
    float turnRate;                                         // guess
    float fastTurnRate;                                     // guess
    ::kernel::ps2mem::BackRef<void> speedParamRef;          // guess
    ::kernel::ps2mem::BackRef<void> runSpeedParamRef;       // guess
    float pathReachRadius;                                  // guess
    ::kernel::ps2mem::BackRef<void> stopCtrlModeRef;        // guess
    ::kernel::ps2mem::BackRef<void> estimateMode0Ref;       // guess
    ::kernel::ps2mem::BackRef<void> estimateMode1Ref;       // guess
    ::kernel::ps2mem::BackRef<void> turnCtrlModeRef;        // guess
    ::kernel::ps2mem::BackRef<void> backCtrlModeRef;        // guess
    float fastTurnAngle;                                    // guess
    ::kernel::ps2mem::BackRef<void> fastTurnMotionRRef;     // guess
    ::kernel::ps2mem::BackRef<void> fastTurnMotionLRef;     // guess
    ::kernel::ps2mem::BackRef<void> stopTurnMotionRef;      // guess
    ::kernel::ps2mem::BackRef<void> stopTurnMotionLRef;     // guess
    ::kernel::ps2mem::BackRef<void> runStopTurnMotion0Ref;  // guess
    ::kernel::ps2mem::BackRef<void> runStopTurnMotion1Ref;  // guess
    ::kernel::ps2mem::BackRef<void> runMotionRef;           // guess
    ::kernel::ps2mem::BackRef<void> walkMotionRef;          // guess
    float estimateScale;                                    // guess
    float stopEstimateAngle;                                // guess
    float moveEstimateTime;                                 // guess
    float moveEstimateAngle;                                // guess
    ::kernel::ps2mem::BackRef<void> stopFarMotionRef;       // guess
    ::kernel::ps2mem::BackRef<void> stopNearMotionRef;      // guess
    ::kernel::ps2mem::BackRef<void> wallNormalMotionRef;    // guess
    float wallCheckDist;                                    // guess
};
static_assert(offsetof(FastLegMoveData, turnRate) == 0x0);
static_assert(offsetof(FastLegMoveData, fastTurnRate) == 0x4);
static_assert(offsetof(FastLegMoveData, speedParamRef) == 0x8);
static_assert(offsetof(FastLegMoveData, runSpeedParamRef) == 0xC);
static_assert(offsetof(FastLegMoveData, pathReachRadius) == 0x10);
static_assert(offsetof(FastLegMoveData, stopCtrlModeRef) == 0x14);
static_assert(offsetof(FastLegMoveData, estimateMode0Ref) == 0x18);
static_assert(offsetof(FastLegMoveData, estimateMode1Ref) == 0x1C);
static_assert(offsetof(FastLegMoveData, turnCtrlModeRef) == 0x20);
static_assert(offsetof(FastLegMoveData, backCtrlModeRef) == 0x24);
static_assert(offsetof(FastLegMoveData, fastTurnAngle) == 0x28);
static_assert(offsetof(FastLegMoveData, fastTurnMotionRRef) == 0x2C);
static_assert(offsetof(FastLegMoveData, fastTurnMotionLRef) == 0x30);
static_assert(offsetof(FastLegMoveData, stopTurnMotionRef) == 0x34);
static_assert(offsetof(FastLegMoveData, stopTurnMotionLRef) == 0x38);
static_assert(offsetof(FastLegMoveData, runStopTurnMotion0Ref) == 0x3C);
static_assert(offsetof(FastLegMoveData, runStopTurnMotion1Ref) == 0x40);
static_assert(offsetof(FastLegMoveData, runMotionRef) == 0x44);
static_assert(offsetof(FastLegMoveData, walkMotionRef) == 0x48);
static_assert(offsetof(FastLegMoveData, estimateScale) == 0x4C);
static_assert(offsetof(FastLegMoveData, stopEstimateAngle) == 0x50);
static_assert(offsetof(FastLegMoveData, moveEstimateTime) == 0x54);
static_assert(offsetof(FastLegMoveData, moveEstimateAngle) == 0x58);
static_assert(offsetof(FastLegMoveData, stopFarMotionRef) == 0x5C);
static_assert(offsetof(FastLegMoveData, stopNearMotionRef) == 0x60);
static_assert(offsetof(FastLegMoveData, wallNormalMotionRef) == 0x64);
static_assert(offsetof(FastLegMoveData, wallCheckDist) == 0x68);
static_assert(sizeof(FastLegMoveData) == 0x6C);

// A row of the slowleg_movectrl sheet (_SlowLegMoveData). rotationLimit is degrees.
struct SlowLegMoveData {
    float rotationLimit;                              // guess
    ::kernel::ps2mem::BackRef<void> turnMotionRef;    // guess
    ::kernel::ps2mem::BackRef<void> walkMotionRef;    // guess
    ::kernel::ps2mem::BackRef<void> walkMotion2Ref;   // guess
    ::kernel::ps2mem::BackRef<void> dashMotionRef;    // guess
    ::kernel::ps2mem::BackRef<void> dashMotion2Ref;   // guess
    float motScaleMin;                                // guess
    float motScaleRate;                               // guess
    float motScaleInterp;                             // guess
    ::kernel::ps2mem::BackRef<void> stopCtrlModeRef;  // guess
    ::kernel::ps2mem::BackRef<void> turnCtrlModeRef;  // guess
    ::kernel::ps2mem::BackRef<void> backCtrlModeRef;  // guess
    ::kernel::ps2mem::BackRef<void> motion30Ref;
    ::kernel::ps2mem::BackRef<void> slideCtrlModeRef;  // guess
    ::kernel::ps2mem::BackRef<void> motionNodeRef;     // guess
    float nodeRayLength;                               // guess
};
static_assert(offsetof(SlowLegMoveData, rotationLimit) == 0x0);
static_assert(offsetof(SlowLegMoveData, turnMotionRef) == 0x4);
static_assert(offsetof(SlowLegMoveData, walkMotionRef) == 0x8);
static_assert(offsetof(SlowLegMoveData, walkMotion2Ref) == 0xC);
static_assert(offsetof(SlowLegMoveData, dashMotionRef) == 0x10);
static_assert(offsetof(SlowLegMoveData, dashMotion2Ref) == 0x14);
static_assert(offsetof(SlowLegMoveData, motScaleMin) == 0x18);
static_assert(offsetof(SlowLegMoveData, motScaleRate) == 0x1C);
static_assert(offsetof(SlowLegMoveData, motScaleInterp) == 0x20);
static_assert(offsetof(SlowLegMoveData, stopCtrlModeRef) == 0x24);
static_assert(offsetof(SlowLegMoveData, turnCtrlModeRef) == 0x28);
static_assert(offsetof(SlowLegMoveData, backCtrlModeRef) == 0x2C);
static_assert(offsetof(SlowLegMoveData, motion30Ref) == 0x30);
static_assert(offsetof(SlowLegMoveData, slideCtrlModeRef) == 0x34);
static_assert(offsetof(SlowLegMoveData, motionNodeRef) == 0x38);
static_assert(offsetof(SlowLegMoveData, nodeRayLength) == 0x3C);
static_assert(sizeof(SlowLegMoveData) == 0x40);

// A row of human_movectrl (_HumanMoveData, 0x8, ref 0): createHumanCtrlWork reads the first record of the sheet.
struct HumanMoveData {
    ::kernel::ps2mem::BackRef<void> stopCtrlModeRef;  // the record _setStopCtrlModeBaseMoveWork takes  // guess
    float pathReachRadius;                            // copied to HumanCtrlWork::pathReachRadius  // guess
};
static_assert(offsetof(HumanMoveData, stopCtrlModeRef) == 0x0);
static_assert(offsetof(HumanMoveData, pathReachRadius) == 0x4);
static_assert(sizeof(HumanMoveData) == 0x8);

// A row of multi_movectrl (_MultiMoveData, 0x8, refs 0 and 4): a two-controller character's move params.
struct MultiMoveData {
    ::kernel::ps2mem::BackRef<void> slowLegMoveRef;  // createSlowLegCtrlWork's param ref  // guess
    ::kernel::ps2mem::BackRef<void> birdMoveRef;     // createBirdCtrlWork's param ref (the second move work)  // guess
};
static_assert(offsetof(MultiMoveData, slowLegMoveRef) == 0x0);
static_assert(offsetof(MultiMoveData, birdMoveRef) == 0x4);
static_assert(sizeof(MultiMoveData) == 0x8);

}  // namespace gamecore
