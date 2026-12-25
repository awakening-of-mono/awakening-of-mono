#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// The move control work variants held at SCRDataCtrlWork::moveCtrlWork, chosen by ctrlType. No allocation sizes
// them: they live inside the 0x320 member, so no variant has a sizeof assert.
namespace manager {
struct CharacterClass;
struct LayoutClass;
}  // namespace manager

namespace gamecore {

struct UserPathWork;

struct BaseMoveWork {
    std::int32_t attainFlag;
    std::int32_t exec;
    std::uint8_t pad08[0x8];
    float passagePos[4];
    std::uint32_t stopCtrlMode;
    std::int32_t backVolume;
    std::int32_t slideVolume;
    std::uint8_t pad2C[0x4];
};
static_assert(offsetof(BaseMoveWork, attainFlag) == 0x0);
static_assert(offsetof(BaseMoveWork, exec) == 0x4);
static_assert(offsetof(BaseMoveWork, passagePos) == 0x10);
static_assert(offsetof(BaseMoveWork, stopCtrlMode) == 0x20);
static_assert(offsetof(BaseMoveWork, backVolume) == 0x24);
static_assert(offsetof(BaseMoveWork, slideVolume) == 0x28);

struct WormCtrlWork {
    BaseMoveWork base;
    std::int32_t approachLocked;  // guess
    float bestAttainDist;         // guess
    std::uint8_t pad38[0x8];
    float bestAttainPos[4];      // guess
    std::int32_t attainReached;  // guess
    float pathReachRadius;       // guess
    float maxAttainSpeed;        // guess
    float acceleParam5C;
    float acceleParam60;
    float decelAccel;   // guess
    float decelInterp;  // guess
    float rotParam6C;
    float rotParam70;
    float worldPitchLimitLower;
    float worldPitchLimitUpper;
    float rotColCheckWidth;          // guess
    std::uint32_t groundCheckMode0;  // guess
    std::uint32_t groundCheckMode1;  // guess
    float fallGravCoff;
    float maxFallSpeed;
    float groundFrictionCoff;
    float underFrictionCoff;
    float moveAccel;       // guess
    float moveSpeed;       // guess
    float rotRateQuat[4];  // guess
    float attainSpeed;
    float fallSpeed;  // guess
    float attackParam;
    std::uint32_t offsetMode;
    float offsetParamC0;
    float offsetParamC4;
    std::int32_t offsetHeightLock;  // guess
    float offsetBaseY;              // guess
    std::int32_t chkKeepHit;
    std::int32_t onFlatGround;  // guess
    std::int32_t rotColCheck;
    std::int32_t middleTarget;
    std::int32_t obstacle;
    std::int32_t selfEvasionUp;
    std::int32_t burying;
    std::int32_t type;
    std::uint32_t colOffsetJudgeFunc;
};
static_assert(offsetof(WormCtrlWork, base) == 0x0);
static_assert(offsetof(WormCtrlWork, approachLocked) == 0x30);
static_assert(offsetof(WormCtrlWork, bestAttainDist) == 0x34);
static_assert(offsetof(WormCtrlWork, bestAttainPos) == 0x40);
static_assert(offsetof(WormCtrlWork, attainReached) == 0x50);
static_assert(offsetof(WormCtrlWork, pathReachRadius) == 0x54);
static_assert(offsetof(WormCtrlWork, maxAttainSpeed) == 0x58);
static_assert(offsetof(WormCtrlWork, acceleParam5C) == 0x5C);
static_assert(offsetof(WormCtrlWork, acceleParam60) == 0x60);
static_assert(offsetof(WormCtrlWork, decelAccel) == 0x64);
static_assert(offsetof(WormCtrlWork, decelInterp) == 0x68);
static_assert(offsetof(WormCtrlWork, rotParam6C) == 0x6C);
static_assert(offsetof(WormCtrlWork, rotParam70) == 0x70);
static_assert(offsetof(WormCtrlWork, worldPitchLimitLower) == 0x74);
static_assert(offsetof(WormCtrlWork, worldPitchLimitUpper) == 0x78);
static_assert(offsetof(WormCtrlWork, rotColCheckWidth) == 0x7C);
static_assert(offsetof(WormCtrlWork, groundCheckMode0) == 0x80);
static_assert(offsetof(WormCtrlWork, groundCheckMode1) == 0x84);
static_assert(offsetof(WormCtrlWork, fallGravCoff) == 0x88);
static_assert(offsetof(WormCtrlWork, maxFallSpeed) == 0x8C);
static_assert(offsetof(WormCtrlWork, groundFrictionCoff) == 0x90);
static_assert(offsetof(WormCtrlWork, underFrictionCoff) == 0x94);
static_assert(offsetof(WormCtrlWork, moveAccel) == 0x98);
static_assert(offsetof(WormCtrlWork, moveSpeed) == 0x9C);
static_assert(offsetof(WormCtrlWork, rotRateQuat) == 0xA0);
static_assert(offsetof(WormCtrlWork, attainSpeed) == 0xB0);
static_assert(offsetof(WormCtrlWork, fallSpeed) == 0xB4);
static_assert(offsetof(WormCtrlWork, attackParam) == 0xB8);
static_assert(offsetof(WormCtrlWork, offsetMode) == 0xBC);
static_assert(offsetof(WormCtrlWork, offsetParamC0) == 0xC0);
static_assert(offsetof(WormCtrlWork, offsetParamC4) == 0xC4);
static_assert(offsetof(WormCtrlWork, offsetHeightLock) == 0xC8);
static_assert(offsetof(WormCtrlWork, offsetBaseY) == 0xCC);
static_assert(offsetof(WormCtrlWork, chkKeepHit) == 0xD0);
static_assert(offsetof(WormCtrlWork, onFlatGround) == 0xD4);
static_assert(offsetof(WormCtrlWork, rotColCheck) == 0xD8);
static_assert(offsetof(WormCtrlWork, middleTarget) == 0xDC);
static_assert(offsetof(WormCtrlWork, obstacle) == 0xE0);
static_assert(offsetof(WormCtrlWork, selfEvasionUp) == 0xE4);
static_assert(offsetof(WormCtrlWork, burying) == 0xE8);
static_assert(offsetof(WormCtrlWork, type) == 0xEC);
static_assert(offsetof(WormCtrlWork, colOffsetJudgeFunc) == 0xF0);
// WormCtrlWork::offsetMode (SCRWormStatus::offsetMode via setOffsetParamWormCtrlWork) as apply_move_type_y_offset
// reads it: 1 adds offsetParamC0 to Y, 2 and 3 follow the ground (3 also steers attack_target_direction), 4 and 5 set
// Y to offsetParamC0; with 4 the layout Y is not captured and integrateWormCtrlWork eases onto the height and locks.
enum WormOffsetMode : std::uint32_t {
    kWormOffsetNone = 0,
    kWormOffsetAddY = 1,
    kWormOffsetGround = 2,     // guess
    kWormOffsetGroundAim = 3,  // guess
    kWormOffsetHeightLock = 4,
    kWormOffsetHeight = 5,  // guess
};
// WormCtrlWork::type: createWormCtrlWork writes 0; setTypeWormCtrlWork gets 1 only from nico_nargaBossStart and 2 only
// from nico_unagiBossStart.
enum WormCtrlType : std::int32_t {
    kWormTypeDefault = 0,
    kWormTypeNarga = 1,
    kWormTypeUnagi = 2,
};

struct HorseCtrlWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveWork base;
    std::int32_t finalAttainWalk;
    std::int32_t dash;
    std::int32_t wallStop;
    std::int32_t freeze;
    float allowMaxSpeed;
    std::int32_t limitMode;
    std::uint8_t pad48[0x8];
    float lastPassagePos[4];            // guess
    float prevSteerAngle;               // guess
    float rotationLimit;                // guess
    float estimateScale;                // guess
    float stopEstimateAngle;            // guess
    float moveEstimateTime;             // guess
    float moveEstimateAngle;            // guess
    Ptr32<std::uint8_t> limitMode1Def;  // guess
    std::uint32_t limitMode2Def;        // guess
    Ptr32<std::uint8_t> limitMode3Def;  // guess
    float pathReachRadius;              // guess
    float moveSpeed;                    // guess
    float unused_8C;                    // written, never read
    std::uint32_t fastTurnMode;         // guess
    std::uint32_t unused_94;            // written, never read
    std::uint32_t wallStopMode0;        // guess
    std::uint32_t wallStopMode1;        // guess
    float peakMotionSpeed;              // guess
    float peakInterpSpeed;              // guess
    float timeSincePeak;                // guess
    std::uint32_t stopMotion;           // guess
    std::uint32_t surfaceNormalMotion;  // guess
    std::uint32_t unused_B4;            // written, never read
    std::uint8_t padB8[0x8];
    float latchedSurfaceNormal[4];      // guess
    std::int32_t surfaceNormalLatched;  // guess
    std::int32_t approachLocked;        // guess
    std::uint8_t padD8[0x8];
    float steerTargetPos[4];  // guess
    float interpSpeed;
};
static_assert(offsetof(HorseCtrlWork, base) == 0x0);
static_assert(offsetof(HorseCtrlWork, finalAttainWalk) == 0x30);
static_assert(offsetof(HorseCtrlWork, dash) == 0x34);
static_assert(offsetof(HorseCtrlWork, wallStop) == 0x38);
static_assert(offsetof(HorseCtrlWork, freeze) == 0x3C);
static_assert(offsetof(HorseCtrlWork, allowMaxSpeed) == 0x40);
static_assert(offsetof(HorseCtrlWork, limitMode) == 0x44);
static_assert(offsetof(HorseCtrlWork, lastPassagePos) == 0x50);
static_assert(offsetof(HorseCtrlWork, prevSteerAngle) == 0x60);
static_assert(offsetof(HorseCtrlWork, rotationLimit) == 0x64);
static_assert(offsetof(HorseCtrlWork, estimateScale) == 0x68);
static_assert(offsetof(HorseCtrlWork, stopEstimateAngle) == 0x6C);
static_assert(offsetof(HorseCtrlWork, moveEstimateTime) == 0x70);
static_assert(offsetof(HorseCtrlWork, moveEstimateAngle) == 0x74);
static_assert(offsetof(HorseCtrlWork, limitMode1Def) == 0x78);
static_assert(offsetof(HorseCtrlWork, limitMode2Def) == 0x7C);
static_assert(offsetof(HorseCtrlWork, limitMode3Def) == 0x80);
static_assert(offsetof(HorseCtrlWork, pathReachRadius) == 0x84);
static_assert(offsetof(HorseCtrlWork, moveSpeed) == 0x88);
static_assert(offsetof(HorseCtrlWork, unused_8C) == 0x8C);
static_assert(offsetof(HorseCtrlWork, fastTurnMode) == 0x90);
static_assert(offsetof(HorseCtrlWork, unused_94) == 0x94);
static_assert(offsetof(HorseCtrlWork, wallStopMode0) == 0x98);
static_assert(offsetof(HorseCtrlWork, wallStopMode1) == 0x9C);
static_assert(offsetof(HorseCtrlWork, peakMotionSpeed) == 0xA0);
static_assert(offsetof(HorseCtrlWork, peakInterpSpeed) == 0xA4);
static_assert(offsetof(HorseCtrlWork, timeSincePeak) == 0xA8);
static_assert(offsetof(HorseCtrlWork, stopMotion) == 0xAC);
static_assert(offsetof(HorseCtrlWork, surfaceNormalMotion) == 0xB0);
static_assert(offsetof(HorseCtrlWork, unused_B4) == 0xB4);
static_assert(offsetof(HorseCtrlWork, latchedSurfaceNormal) == 0xC0);
static_assert(offsetof(HorseCtrlWork, surfaceNormalLatched) == 0xD0);
static_assert(offsetof(HorseCtrlWork, approachLocked) == 0xD4);
static_assert(offsetof(HorseCtrlWork, steerTargetPos) == 0xE0);
static_assert(offsetof(HorseCtrlWork, interpSpeed) == 0xF0);

// The record HorseCtrlWork::limitMode1Def..limitMode3Def address, picked by limitMode. Only the members updateMovementSteering reads.
struct HorseLimitModeDef {  // guess
    float speedLimit;       // guess
    std::uint8_t pad04[0x8];
    float motionMaxSpeed;  // guess
};
static_assert(offsetof(HorseLimitModeDef, speedLimit) == 0x0);
static_assert(offsetof(HorseLimitModeDef, motionMaxSpeed) == 0xC);

// createHumanCtrlWork's work; dash is what setDashHumanCtrlWork stores. Only the words past BaseMoveWork
// that its creator and setter touch: no sizeof assert.
struct HumanCtrlWork {
    BaseMoveWork base;
    std::uint32_t dash;
    float pathReachRadius;  // guess
};
static_assert(offsetof(HumanCtrlWork, base) == 0x0);
static_assert(offsetof(HumanCtrlWork, dash) == 0x30);
static_assert(offsetof(HumanCtrlWork, pathReachRadius) == 0x34);

// ctrlType 0 (createFastLegCtrlWork). Bound below only by +0x120, a quadword: no sizeof assert.
struct FastLegCtrlWork {
    BaseMoveWork base;
    std::uint32_t finalAttainWalk;
    std::uint32_t dash;
    std::uint32_t back;
    std::uint32_t notFastTurn;
    std::uint32_t runStopTurn;
    std::uint32_t walkStopTurn;
    std::uint32_t curveCollision;
    float runStopTurnAngle;
    float allowMaxSpeed;
    std::uint8_t pad54[0xC];
    float lastPassagePos[4];           // guess
    float prevSteerAngle;              // guess
    float turnRate;                    // guess
    float fastTurnRate;                // guess; also halved as an angle threshold
    float minAllowMaxSpeed;            // guess
    float runMaxSpeed;                 // guess
    float speedAtMaxThreshold;         // guess
    float pathReachRadius;             // guess
    std::uint32_t estimateMode0;       // guess
    std::uint32_t estimateMode1;       // guess
    std::uint32_t backCtrlMode;        // guess
    std::uint32_t turnCtrlMode;        // guess
    float fastTurnAngle;               // guess
    std::uint32_t fastTurnMotionR;     // guess
    std::uint32_t fastTurnMotionL;     // guess
    float stopTurnAngle;               // guess
    std::uint32_t stopTurnMotion;      // guess
    std::uint32_t stopTurnMotionL;     // guess
    std::uint32_t runStopTurnMotion0;  // guess
    std::uint32_t runStopTurnMotion1;  // guess
    std::uint32_t wallNormalMotion;    // guess
    float wallCheckDist;               // guess
    float runMotionSpeed;              // guess
    float walkMotionSpeed;             // guess
    float estimateScale;               // guess
    float stopEstimateAngle;           // guess
    float moveEstimateTime;            // guess
    float moveEstimateAngle;           // guess
    float stopDistFar;                 // guess
    float stopDistNear;                // guess
    float peakMotionSpeed;             // guess
    float peakInterpSpeed;             // guess
    float timeSincePeak;               // guess
    std::uint32_t stopMotion;          // guess
    std::uint32_t approachLocked;      // guess
    std::uint8_t padF8[0x8];
    float steerTargetPos[4];   // guess
    float rootTurnScaleRatio;  // guess
    float interpSpeed;         // guess
    std::uint8_t pad118[0x8];
    float latchedWallNormal[4];  // guess
};
static_assert(offsetof(FastLegCtrlWork, base) == 0x0);
static_assert(offsetof(FastLegCtrlWork, finalAttainWalk) == 0x30);
static_assert(offsetof(FastLegCtrlWork, dash) == 0x34);
static_assert(offsetof(FastLegCtrlWork, back) == 0x38);
static_assert(offsetof(FastLegCtrlWork, notFastTurn) == 0x3C);
static_assert(offsetof(FastLegCtrlWork, runStopTurn) == 0x40);
static_assert(offsetof(FastLegCtrlWork, walkStopTurn) == 0x44);
static_assert(offsetof(FastLegCtrlWork, curveCollision) == 0x48);
static_assert(offsetof(FastLegCtrlWork, runStopTurnAngle) == 0x4C);
static_assert(offsetof(FastLegCtrlWork, allowMaxSpeed) == 0x50);
static_assert(offsetof(FastLegCtrlWork, pad54) == 0x54);
static_assert(offsetof(FastLegCtrlWork, lastPassagePos) == 0x60);
static_assert(offsetof(FastLegCtrlWork, prevSteerAngle) == 0x70);
static_assert(offsetof(FastLegCtrlWork, turnRate) == 0x74);
static_assert(offsetof(FastLegCtrlWork, fastTurnRate) == 0x78);
static_assert(offsetof(FastLegCtrlWork, minAllowMaxSpeed) == 0x7C);
static_assert(offsetof(FastLegCtrlWork, runMaxSpeed) == 0x80);
static_assert(offsetof(FastLegCtrlWork, speedAtMaxThreshold) == 0x84);
static_assert(offsetof(FastLegCtrlWork, pathReachRadius) == 0x88);
static_assert(offsetof(FastLegCtrlWork, estimateMode0) == 0x8C);
static_assert(offsetof(FastLegCtrlWork, estimateMode1) == 0x90);
static_assert(offsetof(FastLegCtrlWork, backCtrlMode) == 0x94);
static_assert(offsetof(FastLegCtrlWork, turnCtrlMode) == 0x98);
static_assert(offsetof(FastLegCtrlWork, fastTurnAngle) == 0x9C);
static_assert(offsetof(FastLegCtrlWork, fastTurnMotionR) == 0xA0);
static_assert(offsetof(FastLegCtrlWork, fastTurnMotionL) == 0xA4);
static_assert(offsetof(FastLegCtrlWork, stopTurnAngle) == 0xA8);
static_assert(offsetof(FastLegCtrlWork, stopTurnMotion) == 0xAC);
static_assert(offsetof(FastLegCtrlWork, stopTurnMotionL) == 0xB0);
static_assert(offsetof(FastLegCtrlWork, runStopTurnMotion0) == 0xB4);
static_assert(offsetof(FastLegCtrlWork, runStopTurnMotion1) == 0xB8);
static_assert(offsetof(FastLegCtrlWork, wallNormalMotion) == 0xBC);
static_assert(offsetof(FastLegCtrlWork, wallCheckDist) == 0xC0);
static_assert(offsetof(FastLegCtrlWork, runMotionSpeed) == 0xC4);
static_assert(offsetof(FastLegCtrlWork, walkMotionSpeed) == 0xC8);
static_assert(offsetof(FastLegCtrlWork, estimateScale) == 0xCC);
static_assert(offsetof(FastLegCtrlWork, stopEstimateAngle) == 0xD0);
static_assert(offsetof(FastLegCtrlWork, moveEstimateTime) == 0xD4);
static_assert(offsetof(FastLegCtrlWork, moveEstimateAngle) == 0xD8);
static_assert(offsetof(FastLegCtrlWork, stopDistFar) == 0xDC);
static_assert(offsetof(FastLegCtrlWork, stopDistNear) == 0xE0);
static_assert(offsetof(FastLegCtrlWork, peakMotionSpeed) == 0xE4);
static_assert(offsetof(FastLegCtrlWork, peakInterpSpeed) == 0xE8);
static_assert(offsetof(FastLegCtrlWork, timeSincePeak) == 0xEC);
static_assert(offsetof(FastLegCtrlWork, stopMotion) == 0xF0);
static_assert(offsetof(FastLegCtrlWork, approachLocked) == 0xF4);
static_assert(offsetof(FastLegCtrlWork, padF8) == 0xF8);
static_assert(offsetof(FastLegCtrlWork, steerTargetPos) == 0x100);
static_assert(offsetof(FastLegCtrlWork, rootTurnScaleRatio) == 0x110);
static_assert(offsetof(FastLegCtrlWork, interpSpeed) == 0x114);
static_assert(offsetof(FastLegCtrlWork, pad118) == 0x118);
static_assert(offsetof(FastLegCtrlWork, latchedWallNormal) == 0x120);

// ctrlType 1 (createSlowLegCtrlWork). For ctrlType 4 the bird work follows at +0xB0 of the same member, so this
// is at most 0xB0; the highest access is +0xA4. No sizeof assert.
struct SlowLegCtrlWork {
    BaseMoveWork base;
    std::uint32_t dash;
    std::uint32_t moveMode;
    float motScaleMax;
    std::uint32_t stabilizeY;
    float attainMotScale;
    float walkMotionMagnitude;          // guess
    float walkMotionRatio;              // guess
    float rotationLimit;                // guess
    float dashMotionMagnitude;          // guess
    float dashMotionRatio;              // guess
    float motScaleMin;                  // guess
    float motScaleRate;                 // guess
    float motScaleInterp;               // guess
    std::uint32_t backCtrlMode;         // guess
    float unused_68;                    // written, never read
    std::uint32_t turnCtrlMode;         // guess
    std::uint32_t slideCtrlMode;        // guess
    float motScaleDelta;                // guess
    float prevMotScale;                 // guess
    std::uint32_t hasWalkMotion2;       // guess
    float walkMotion2Magnitude;         // guess
    float walkMotion2Angle;             // guess
    float turnMotionAngle;              // guess
    float dashMotion2Magnitude;         // guess
    float dashMotion2Angle;             // guess
    std::uint32_t unused_94;            // only zeroed
    std::int32_t prevHasMotionRootDir;  // guess
    std::int32_t guardMode;
    float nodeRayLength;       // guess
    std::uint32_t motionNode;  // guess
};
static_assert(offsetof(SlowLegCtrlWork, base) == 0x0);
static_assert(offsetof(SlowLegCtrlWork, dash) == 0x30);
static_assert(offsetof(SlowLegCtrlWork, moveMode) == 0x34);
static_assert(offsetof(SlowLegCtrlWork, motScaleMax) == 0x38);
static_assert(offsetof(SlowLegCtrlWork, stabilizeY) == 0x3C);
static_assert(offsetof(SlowLegCtrlWork, attainMotScale) == 0x40);
static_assert(offsetof(SlowLegCtrlWork, walkMotionMagnitude) == 0x44);
static_assert(offsetof(SlowLegCtrlWork, walkMotionRatio) == 0x48);
static_assert(offsetof(SlowLegCtrlWork, rotationLimit) == 0x4C);
static_assert(offsetof(SlowLegCtrlWork, dashMotionMagnitude) == 0x50);
static_assert(offsetof(SlowLegCtrlWork, dashMotionRatio) == 0x54);
static_assert(offsetof(SlowLegCtrlWork, motScaleMin) == 0x58);
static_assert(offsetof(SlowLegCtrlWork, motScaleRate) == 0x5C);
static_assert(offsetof(SlowLegCtrlWork, motScaleInterp) == 0x60);
static_assert(offsetof(SlowLegCtrlWork, backCtrlMode) == 0x64);
static_assert(offsetof(SlowLegCtrlWork, unused_68) == 0x68);
static_assert(offsetof(SlowLegCtrlWork, turnCtrlMode) == 0x6C);
static_assert(offsetof(SlowLegCtrlWork, slideCtrlMode) == 0x70);
static_assert(offsetof(SlowLegCtrlWork, motScaleDelta) == 0x74);
static_assert(offsetof(SlowLegCtrlWork, prevMotScale) == 0x78);
static_assert(offsetof(SlowLegCtrlWork, hasWalkMotion2) == 0x7C);
static_assert(offsetof(SlowLegCtrlWork, walkMotion2Magnitude) == 0x80);
static_assert(offsetof(SlowLegCtrlWork, walkMotion2Angle) == 0x84);
static_assert(offsetof(SlowLegCtrlWork, turnMotionAngle) == 0x88);
static_assert(offsetof(SlowLegCtrlWork, dashMotion2Magnitude) == 0x8C);
static_assert(offsetof(SlowLegCtrlWork, dashMotion2Angle) == 0x90);
static_assert(offsetof(SlowLegCtrlWork, unused_94) == 0x94);
static_assert(offsetof(SlowLegCtrlWork, prevHasMotionRootDir) == 0x98);
static_assert(offsetof(SlowLegCtrlWork, guardMode) == 0x9C);
static_assert(offsetof(SlowLegCtrlWork, nodeRayLength) == 0xA0);
static_assert(offsetof(SlowLegCtrlWork, motionNode) == 0xA4);

// ctrlType 2 (createBirdCtrlWork). In ctrlType 4 it starts at +0xB0 of the 0x320 member, so it is at most 0x270;
// clearBirdCtrlState's sqc2 at +0x260 reaches that end.
struct BirdCtrlWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveWork base;
    std::uint32_t routeAttack;  // guess
    std::uint32_t flapWing;
    std::int32_t hovering;
    std::int32_t hoverAttack;
    std::int32_t approachLocked;  // guess
    float steerTargetSpeed;       // guess
    std::uint8_t pad48[0x8];
    float steerTargetPos[4];        // guess
    std::int32_t attainReached;     // guess
    std::uint32_t landingCtrlMode;  // guess
    float rollClearanceDist;        // guess
    float pitchClearanceDist;       // guess
    float thirdClearanceDist;  // move data +0x10, maxed into groundCheckDist with the roll/pitch clearances  // guess
    float groundCheckDist;     // guess
    float flapClearanceDist;   // guess
    float pathReachRadius;     // guess
    float thrustAccel;         // guess
    float gravityAccel;        // guess
    float dragCoff;            // guess
    float brakeDragCoff;       // guess
    float levelMinSpeed;       // guess
    float minSpeed;            // guess
    float maxPitchRate;        // guess
    float maxTurnRate;         // guess
    float turnRollRatio;       // guess
    float rollLimit;           // guess
    float rotInterpTime;       // guess
    float unused_AC;           // written, never read
    float rootVelScale;        // guess
    float flapThrustAccel;     // guess
    float flapDragCoff;        // guess
    std::uint32_t flapMotion;  // guess
    Ptr32<std::uint8_t> stopMotion;         // guess
    float unused_C4;                        // written, never read
    float stopMotionDist;                   // guess
    float stopMotionSpeed;                  // guess
    Ptr32<std::uint8_t> hoverAttackMotion;  // guess
    float unused_D4;                        // written, never read
    float hoverAttackDist;                  // guess
    float hoverAttackSpeed;                 // guess
    float hoverApproachDist;                // guess
    std::uint8_t padE4[0xC];
    float stopMotionRoot[4];  // guess
    float stopTurnTime;       // guess
    float stopApproachDist;   // guess
    std::uint8_t pad108[0x8];
    float stopStartPos[4];  // guess
    float stopGoalPos[4];   // guess
    float stopTime;         // guess
    float stopRemainDist;   // guess
    float stopStartFrame;   // guess
    std::uint8_t pad13C[0x4];
    float stopStartQuat[4];        // guess
    float stopRootHeight;          // guess
    std::int32_t routeAttackMode;  // guess
    std::uint8_t pad158[0x8];
    float routeAttackPos[4];            // guess
    float attackStartPos[4];            // guess
    float attackStartQuat[4];           // guess
    float attackModeTime;               // guess
    float routeAttackRadius;            // guess
    float routeAttackHeight;            // guess
    float routeAttackRadiusMargin;      // guess
    float attackDelay;                  // guess
    float routeAttackMinSpeed;          // guess
    std::int32_t landingActive;         // guess
    std::int32_t unused_1AC;            // only zeroed
    float unused_1B0[4];                // written, never read
    Ptr32<std::uint8_t> landingMotion;  // guess
    std::uint8_t pad1C4[0xC];
    float landingRootFirst[4];     // guess
    float landingRootLast[4];      // guess
    float landingPitchLimit;       // guess
    float landingGravityAccel;     // guess
    float landingPitch;            // guess
    float landingSpeed;            // guess
    std::uint32_t lookBackMotion;  // guess
    std::uint8_t pad204[0xC];
    float motionShiftQuat[4];  // guess
    float motionShiftSpeed;    // guess
    float moveSpeed;           // guess
    float prevMoveAccel;       // guess
    float moveAccel;           // guess
    float roll;                // guess
    float rollSpeed;           // guess
    std::uint8_t pad238[0x8];
    float rotQuat[4];    // guess
    float lastQuat[4];   // guess
    float routeQuat[4];  // guess
};
static_assert(offsetof(BirdCtrlWork, base) == 0x0);
static_assert(offsetof(BirdCtrlWork, routeAttack) == 0x30);
static_assert(offsetof(BirdCtrlWork, flapWing) == 0x34);
static_assert(offsetof(BirdCtrlWork, hovering) == 0x38);
static_assert(offsetof(BirdCtrlWork, hoverAttack) == 0x3C);
static_assert(offsetof(BirdCtrlWork, approachLocked) == 0x40);
static_assert(offsetof(BirdCtrlWork, steerTargetSpeed) == 0x44);
static_assert(offsetof(BirdCtrlWork, pad48) == 0x48);
static_assert(offsetof(BirdCtrlWork, steerTargetPos) == 0x50);
static_assert(offsetof(BirdCtrlWork, attainReached) == 0x60);
static_assert(offsetof(BirdCtrlWork, landingCtrlMode) == 0x64);
static_assert(offsetof(BirdCtrlWork, rollClearanceDist) == 0x68);
static_assert(offsetof(BirdCtrlWork, pitchClearanceDist) == 0x6C);
static_assert(offsetof(BirdCtrlWork, thirdClearanceDist) == 0x70);
static_assert(offsetof(BirdCtrlWork, groundCheckDist) == 0x74);
static_assert(offsetof(BirdCtrlWork, flapClearanceDist) == 0x78);
static_assert(offsetof(BirdCtrlWork, pathReachRadius) == 0x7C);
static_assert(offsetof(BirdCtrlWork, thrustAccel) == 0x80);
static_assert(offsetof(BirdCtrlWork, gravityAccel) == 0x84);
static_assert(offsetof(BirdCtrlWork, dragCoff) == 0x88);
static_assert(offsetof(BirdCtrlWork, brakeDragCoff) == 0x8C);
static_assert(offsetof(BirdCtrlWork, levelMinSpeed) == 0x90);
static_assert(offsetof(BirdCtrlWork, minSpeed) == 0x94);
static_assert(offsetof(BirdCtrlWork, maxPitchRate) == 0x98);
static_assert(offsetof(BirdCtrlWork, maxTurnRate) == 0x9C);
static_assert(offsetof(BirdCtrlWork, turnRollRatio) == 0xA0);
static_assert(offsetof(BirdCtrlWork, rollLimit) == 0xA4);
static_assert(offsetof(BirdCtrlWork, rotInterpTime) == 0xA8);
static_assert(offsetof(BirdCtrlWork, unused_AC) == 0xAC);
static_assert(offsetof(BirdCtrlWork, rootVelScale) == 0xB0);
static_assert(offsetof(BirdCtrlWork, flapThrustAccel) == 0xB4);
static_assert(offsetof(BirdCtrlWork, flapDragCoff) == 0xB8);
static_assert(offsetof(BirdCtrlWork, flapMotion) == 0xBC);
static_assert(offsetof(BirdCtrlWork, stopMotion) == 0xC0);
static_assert(offsetof(BirdCtrlWork, unused_C4) == 0xC4);
static_assert(offsetof(BirdCtrlWork, stopMotionDist) == 0xC8);
static_assert(offsetof(BirdCtrlWork, stopMotionSpeed) == 0xCC);
static_assert(offsetof(BirdCtrlWork, hoverAttackMotion) == 0xD0);
static_assert(offsetof(BirdCtrlWork, unused_D4) == 0xD4);
static_assert(offsetof(BirdCtrlWork, hoverAttackDist) == 0xD8);
static_assert(offsetof(BirdCtrlWork, hoverAttackSpeed) == 0xDC);
static_assert(offsetof(BirdCtrlWork, hoverApproachDist) == 0xE0);
static_assert(offsetof(BirdCtrlWork, padE4) == 0xE4);
static_assert(offsetof(BirdCtrlWork, stopMotionRoot) == 0xF0);
static_assert(offsetof(BirdCtrlWork, stopTurnTime) == 0x100);
static_assert(offsetof(BirdCtrlWork, stopApproachDist) == 0x104);
static_assert(offsetof(BirdCtrlWork, pad108) == 0x108);
static_assert(offsetof(BirdCtrlWork, stopStartPos) == 0x110);
static_assert(offsetof(BirdCtrlWork, stopGoalPos) == 0x120);
static_assert(offsetof(BirdCtrlWork, stopTime) == 0x130);
static_assert(offsetof(BirdCtrlWork, stopRemainDist) == 0x134);
static_assert(offsetof(BirdCtrlWork, stopStartFrame) == 0x138);
static_assert(offsetof(BirdCtrlWork, pad13C) == 0x13C);
static_assert(offsetof(BirdCtrlWork, stopStartQuat) == 0x140);
static_assert(offsetof(BirdCtrlWork, stopRootHeight) == 0x150);
static_assert(offsetof(BirdCtrlWork, routeAttackMode) == 0x154);
static_assert(offsetof(BirdCtrlWork, pad158) == 0x158);
static_assert(offsetof(BirdCtrlWork, routeAttackPos) == 0x160);
static_assert(offsetof(BirdCtrlWork, attackStartPos) == 0x170);
static_assert(offsetof(BirdCtrlWork, attackStartQuat) == 0x180);
static_assert(offsetof(BirdCtrlWork, attackModeTime) == 0x190);
static_assert(offsetof(BirdCtrlWork, routeAttackRadius) == 0x194);
static_assert(offsetof(BirdCtrlWork, routeAttackHeight) == 0x198);
static_assert(offsetof(BirdCtrlWork, routeAttackRadiusMargin) == 0x19C);
static_assert(offsetof(BirdCtrlWork, attackDelay) == 0x1A0);
static_assert(offsetof(BirdCtrlWork, routeAttackMinSpeed) == 0x1A4);
static_assert(offsetof(BirdCtrlWork, landingActive) == 0x1A8);
static_assert(offsetof(BirdCtrlWork, unused_1AC) == 0x1AC);
static_assert(offsetof(BirdCtrlWork, unused_1B0) == 0x1B0);
static_assert(offsetof(BirdCtrlWork, landingMotion) == 0x1C0);
static_assert(offsetof(BirdCtrlWork, pad1C4) == 0x1C4);
static_assert(offsetof(BirdCtrlWork, landingRootFirst) == 0x1D0);
static_assert(offsetof(BirdCtrlWork, landingRootLast) == 0x1E0);
static_assert(offsetof(BirdCtrlWork, landingPitchLimit) == 0x1F0);
static_assert(offsetof(BirdCtrlWork, landingGravityAccel) == 0x1F4);
static_assert(offsetof(BirdCtrlWork, landingPitch) == 0x1F8);
static_assert(offsetof(BirdCtrlWork, landingSpeed) == 0x1FC);
static_assert(offsetof(BirdCtrlWork, lookBackMotion) == 0x200);
static_assert(offsetof(BirdCtrlWork, pad204) == 0x204);
static_assert(offsetof(BirdCtrlWork, motionShiftQuat) == 0x210);
static_assert(offsetof(BirdCtrlWork, motionShiftSpeed) == 0x220);
static_assert(offsetof(BirdCtrlWork, moveSpeed) == 0x224);
static_assert(offsetof(BirdCtrlWork, prevMoveAccel) == 0x228);
static_assert(offsetof(BirdCtrlWork, moveAccel) == 0x22C);
static_assert(offsetof(BirdCtrlWork, roll) == 0x230);
static_assert(offsetof(BirdCtrlWork, rollSpeed) == 0x234);
static_assert(offsetof(BirdCtrlWork, pad238) == 0x238);
static_assert(offsetof(BirdCtrlWork, rotQuat) == 0x240);
static_assert(offsetof(BirdCtrlWork, lastQuat) == 0x250);
static_assert(offsetof(BirdCtrlWork, routeQuat) == 0x260);
static_assert(sizeof(BirdCtrlWork) == 0x270);

// _initMovePathWork's a1; every update passes tmp +0xC0, and tmp +0xCC follows.
struct MovePathWork {
    float reachRadius;                // guess
    std::uint32_t passage0HasRadius;  // guess
    std::uint32_t passage1HasRadius;  // guess
};
static_assert(offsetof(MovePathWork, reachRadius) == 0x0);
static_assert(offsetof(MovePathWork, passage0HasRadius) == 0x4);
static_assert(offsetof(MovePathWork, passage1HasRadius) == 0x8);
static_assert(sizeof(MovePathWork) == 0xC);

// The update functions' stack temporary, filled by _initBaseMoveTmpWork. Each variant's own fields start at +0xCC,
// so the head has no sizeof assert.
struct BaseMoveTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<BaseMoveWork> baseMoveWork;
    Ptr32<UserPathWork> pathWork;
    Ptr32<std::uint8_t> object;  // guess
    Ptr32<std::uint8_t> passageWork[2];
    Ptr32<::manager::CharacterClass> characterClass;
    Ptr32<::manager::LayoutClass> layoutClass;
    Ptr32<std::uint32_t> animationClass;  // guess
    float invRotMatrix[4][4];             // guess
    float rotMatrix[4][4];                // guess
    float deltaTime;                      // guess
    float motionRotationLimit;            // guess
    float rotationLimit;                  // guess
    float motionSpeed;                    // guess
    float invMotionRate;                  // guess
    float rootTurnScaleRatio;             // guess
    float rootScaleRatio;                 // guess
    std::uint8_t padBC[0x4];
    MovePathWork movePathWork;
};
static_assert(offsetof(BaseMoveTmpWork, baseMoveWork) == 0x0);
static_assert(offsetof(BaseMoveTmpWork, pathWork) == 0x4);
static_assert(offsetof(BaseMoveTmpWork, object) == 0x8);
static_assert(offsetof(BaseMoveTmpWork, passageWork) == 0xC);
static_assert(offsetof(BaseMoveTmpWork, characterClass) == 0x14);
static_assert(offsetof(BaseMoveTmpWork, layoutClass) == 0x18);
static_assert(offsetof(BaseMoveTmpWork, animationClass) == 0x1C);
static_assert(offsetof(BaseMoveTmpWork, invRotMatrix) == 0x20);
static_assert(offsetof(BaseMoveTmpWork, rotMatrix) == 0x60);
static_assert(offsetof(BaseMoveTmpWork, deltaTime) == 0xA0);
static_assert(offsetof(BaseMoveTmpWork, motionRotationLimit) == 0xA4);
static_assert(offsetof(BaseMoveTmpWork, rotationLimit) == 0xA8);
static_assert(offsetof(BaseMoveTmpWork, motionSpeed) == 0xAC);
static_assert(offsetof(BaseMoveTmpWork, invMotionRate) == 0xB0);
static_assert(offsetof(BaseMoveTmpWork, rootTurnScaleRatio) == 0xB4);
static_assert(offsetof(BaseMoveTmpWork, rootScaleRatio) == 0xB8);
static_assert(offsetof(BaseMoveTmpWork, padBC) == 0xBC);
static_assert(offsetof(BaseMoveTmpWork, movePathWork) == 0xC0);

// updateFastLegCtrlWork's temporary at sp+16; the next local is at sp+448, so it spans at most 0x1B0. No sizeof assert.
struct FastLegTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<FastLegCtrlWork> fastLegCtrlWork;
    float localTargetDir[4];      // guess
    float localBisectDir[4];      // guess
    float localPathDir[4];        // guess
    float localAttainPos[4];      // guess
    float localSelfPos[4];        // guess
    float attainPos[4];           // guess
    float targetDirAngle;         // guess
    float pathDirAngle;           // guess
    float bisectTurnAngle;        // guess
    float attainDist;             // guess
    float speedXZ;                // guess
    std::uint32_t facingFlipped;  // guess
    std::uint32_t wantBack;       // guess
    std::uint32_t hasAttainDir;   // guess
    float attainDir[4];           // guess
    float localAttainDir[4];      // guess
    float attainDirAngle;         // guess
    std::uint8_t pad174[0xC];
    float attainRange[8];
    std::uint32_t attainRangeHit;  // guess
};
static_assert(offsetof(FastLegTmpWork, base) == 0x0);
static_assert(offsetof(FastLegTmpWork, fastLegCtrlWork) == 0xCC);
static_assert(offsetof(FastLegTmpWork, localTargetDir) == 0xD0);
static_assert(offsetof(FastLegTmpWork, localBisectDir) == 0xE0);
static_assert(offsetof(FastLegTmpWork, localPathDir) == 0xF0);
static_assert(offsetof(FastLegTmpWork, localAttainPos) == 0x100);
static_assert(offsetof(FastLegTmpWork, localSelfPos) == 0x110);
static_assert(offsetof(FastLegTmpWork, attainPos) == 0x120);
static_assert(offsetof(FastLegTmpWork, targetDirAngle) == 0x130);
static_assert(offsetof(FastLegTmpWork, pathDirAngle) == 0x134);
static_assert(offsetof(FastLegTmpWork, bisectTurnAngle) == 0x138);
static_assert(offsetof(FastLegTmpWork, attainDist) == 0x13C);
static_assert(offsetof(FastLegTmpWork, speedXZ) == 0x140);
static_assert(offsetof(FastLegTmpWork, facingFlipped) == 0x144);
static_assert(offsetof(FastLegTmpWork, wantBack) == 0x148);
static_assert(offsetof(FastLegTmpWork, hasAttainDir) == 0x14C);
static_assert(offsetof(FastLegTmpWork, attainDir) == 0x150);
static_assert(offsetof(FastLegTmpWork, localAttainDir) == 0x160);
static_assert(offsetof(FastLegTmpWork, attainDirAngle) == 0x170);
static_assert(offsetof(FastLegTmpWork, pad174) == 0x174);
static_assert(offsetof(FastLegTmpWork, attainRange) == 0x180);
static_assert(offsetof(FastLegTmpWork, attainRangeHit) == 0x1A0);

// computeMotionRatioAndAction's result: the move setMoveModeScriptCtrlStatusSlowLeg starts, named from the
// ScriptCtrlDef each arm sets.
enum SlowLegMoveAction : std::int32_t {
    kSlowLegMoveGo = 0,        // SCRAccel, then SCRDash when SlowLegCtrlWork::dash is set
    kSlowLegMoveFastTurn = 1,  // SCRFastR / SCRFastL
    kSlowLegMoveStopTurn = 2,  // SCRStopR / SCRStopL
    kSlowLegMoveStop = 3,      // SCRStop
    kSlowLegMoveBack = 4,      // SCRBack
    kSlowLegMoveBackStop = 5,  // SCRStop; processTurnControlInput turns it like kSlowLegMoveBack
    kSlowLegMoveTrans = 6,     // SCRTransR / SCRTransL
};

// updateSlowLegCtrlWork's temporary at sp+0; the next local is at sp+496, so it spans at most 0x1F0. The slow leg
// never calls _initMovePathWork: base.movePathWork is unread here. No sizeof assert.
struct SlowLegTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<SlowLegCtrlWork> slowLegCtrlWork;
    float localTargetDir[4];     // guess
    float localBisectDir[4];     // guess
    float localPathDir[4];       // guess
    float localAttainPos[4];     // guess
    float localSelfPos[4];       // guess
    float goalPos[4];            // guess
    float localGoalOffset[4];    // guess
    float curMotionMagnitude;    // guess
    float curMotionRatio;        // guess
    float curMotionAngle;        // guess
    float stopMotionMagnitude;   // guess
    float stopMotionRatio;       // guess
    float goalDist;              // guess
    float goalAngle;             // guess
    float attainDirAngle;        // guess
    float motScale;              // guess
    std::uint32_t hasAttainDir;  // guess
    std::uint8_t pad168[0x8];
    float attainDir[4];       // guess
    float localAttainDir[4];  // guess
    float attainPos[4];       // guess
    float attainRange[8];
    std::uint32_t attainRangeHit;  // guess
    float attainMaxDist;           // guess
    float moveMotionMagnitude;     // guess
    float moveMotionRatio;         // guess
    float moveMotion2Magnitude;    // guess
    float moveMotion2Angle;        // guess
    std::uint32_t playerObj;       // guess
    float layoutAngle;             // guess
    std::uint32_t nodeRayHit;      // guess
};
static_assert(offsetof(SlowLegTmpWork, base) == 0x0);
static_assert(offsetof(SlowLegTmpWork, slowLegCtrlWork) == 0xCC);
static_assert(offsetof(SlowLegTmpWork, localTargetDir) == 0xD0);
static_assert(offsetof(SlowLegTmpWork, localBisectDir) == 0xE0);
static_assert(offsetof(SlowLegTmpWork, localPathDir) == 0xF0);
static_assert(offsetof(SlowLegTmpWork, localAttainPos) == 0x100);
static_assert(offsetof(SlowLegTmpWork, localSelfPos) == 0x110);
static_assert(offsetof(SlowLegTmpWork, goalPos) == 0x120);
static_assert(offsetof(SlowLegTmpWork, localGoalOffset) == 0x130);
static_assert(offsetof(SlowLegTmpWork, curMotionMagnitude) == 0x140);
static_assert(offsetof(SlowLegTmpWork, curMotionRatio) == 0x144);
static_assert(offsetof(SlowLegTmpWork, curMotionAngle) == 0x148);
static_assert(offsetof(SlowLegTmpWork, stopMotionMagnitude) == 0x14C);
static_assert(offsetof(SlowLegTmpWork, stopMotionRatio) == 0x150);
static_assert(offsetof(SlowLegTmpWork, goalDist) == 0x154);
static_assert(offsetof(SlowLegTmpWork, goalAngle) == 0x158);
static_assert(offsetof(SlowLegTmpWork, attainDirAngle) == 0x15C);
static_assert(offsetof(SlowLegTmpWork, motScale) == 0x160);
static_assert(offsetof(SlowLegTmpWork, hasAttainDir) == 0x164);
static_assert(offsetof(SlowLegTmpWork, pad168) == 0x168);
static_assert(offsetof(SlowLegTmpWork, attainDir) == 0x170);
static_assert(offsetof(SlowLegTmpWork, localAttainDir) == 0x180);
static_assert(offsetof(SlowLegTmpWork, attainPos) == 0x190);
static_assert(offsetof(SlowLegTmpWork, attainRange) == 0x1A0);
static_assert(offsetof(SlowLegTmpWork, attainRangeHit) == 0x1C0);
static_assert(offsetof(SlowLegTmpWork, attainMaxDist) == 0x1C4);
static_assert(offsetof(SlowLegTmpWork, moveMotionMagnitude) == 0x1C8);
static_assert(offsetof(SlowLegTmpWork, moveMotionRatio) == 0x1CC);
static_assert(offsetof(SlowLegTmpWork, moveMotion2Magnitude) == 0x1D0);
static_assert(offsetof(SlowLegTmpWork, moveMotion2Angle) == 0x1D4);
static_assert(offsetof(SlowLegTmpWork, playerObj) == 0x1D8);
static_assert(offsetof(SlowLegTmpWork, layoutAngle) == 0x1DC);
static_assert(offsetof(SlowLegTmpWork, nodeRayHit) == 0x1E0);

// updateBirdCtrlWork's temporary at sp+0, addressed through s5; its next local is s4 at sp+432, so it spans at most
// 0x1B0. No sizeof assert.
struct BirdTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<BirdCtrlWork> birdCtrlWork;
    float orientQuat[4];       // guess
    float passageDirLocal[4];  // guess
    float bisectDirLocal[4];   // guess
    float nextLegDirLocal[4];  // guess
    float passagePosLocal[4];  // guess
    float ownerPosLocal[4];    // guess
    float passagePos[4];       // guess
    float passageTurn;         // guess
    float passagePitch;        // guess
    float rotQuatTurn;         // guess
    float rotQuatPitch;        // guess
    float rollInterpRatio;     // guess
    float slopeAccel;          // guess
    float dragAccel;           // guess
    float thrustNetAccel;      // guess
    float brakeNetAccel;       // guess
    std::uint8_t pad164[0xC];
    float forwardDir[4];  // guess
    float forwardTurn;    // guess
    float forwardPitch;   // guess
    std::uint8_t pad188[0x18];
    float groundClearance;  // guess
};
static_assert(offsetof(BirdTmpWork, base) == 0x0);
static_assert(offsetof(BirdTmpWork, birdCtrlWork) == 0xCC);
static_assert(offsetof(BirdTmpWork, orientQuat) == 0xD0);
static_assert(offsetof(BirdTmpWork, passageDirLocal) == 0xE0);
static_assert(offsetof(BirdTmpWork, bisectDirLocal) == 0xF0);
static_assert(offsetof(BirdTmpWork, nextLegDirLocal) == 0x100);
static_assert(offsetof(BirdTmpWork, passagePosLocal) == 0x110);
static_assert(offsetof(BirdTmpWork, ownerPosLocal) == 0x120);
static_assert(offsetof(BirdTmpWork, passagePos) == 0x130);
static_assert(offsetof(BirdTmpWork, passageTurn) == 0x140);
static_assert(offsetof(BirdTmpWork, passagePitch) == 0x144);
static_assert(offsetof(BirdTmpWork, rotQuatTurn) == 0x148);
static_assert(offsetof(BirdTmpWork, rotQuatPitch) == 0x14C);
static_assert(offsetof(BirdTmpWork, rollInterpRatio) == 0x150);
static_assert(offsetof(BirdTmpWork, slopeAccel) == 0x154);
static_assert(offsetof(BirdTmpWork, dragAccel) == 0x158);
static_assert(offsetof(BirdTmpWork, thrustNetAccel) == 0x15C);
static_assert(offsetof(BirdTmpWork, brakeNetAccel) == 0x160);
static_assert(offsetof(BirdTmpWork, pad164) == 0x164);
static_assert(offsetof(BirdTmpWork, forwardDir) == 0x170);
static_assert(offsetof(BirdTmpWork, forwardTurn) == 0x180);
static_assert(offsetof(BirdTmpWork, forwardPitch) == 0x184);
static_assert(offsetof(BirdTmpWork, pad188) == 0x188);
static_assert(offsetof(BirdTmpWork, groundClearance) == 0x1A0);

// updateWormCtrlWork's temporary at sp+16 (s3); its next local is s0 at sp+384, so it spans at most 0x170. No
// sizeof assert.
struct WormTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<WormCtrlWork> wormCtrlWork;
    float localTargetDir[4];   // guess
    float localBisectDir[4];   // guess
    float localPathDir[4];     // guess
    float localAttainPos[4];   // guess
    float localSelfPos[4];     // guess
    float localPathRefPos[4];  // guess
    float rotInterpRatio;      // guess
    std::uint8_t pad134[0xC];
    float forwardDir[4];       // guess
    float forwardTurn;         // guess
    float forwardPitch;        // guess
    float targetTurn;          // guess
    float targetPitch;         // guess
    float rotAngleLimit;       // guess
    std::uint32_t nearTarget;  // guess
    std::uint32_t grounded;    // guess
};
static_assert(offsetof(WormTmpWork, base) == 0x0);
static_assert(offsetof(WormTmpWork, wormCtrlWork) == 0xCC);
static_assert(offsetof(WormTmpWork, localTargetDir) == 0xD0);
static_assert(offsetof(WormTmpWork, localBisectDir) == 0xE0);
static_assert(offsetof(WormTmpWork, localPathDir) == 0xF0);
static_assert(offsetof(WormTmpWork, localAttainPos) == 0x100);
static_assert(offsetof(WormTmpWork, localSelfPos) == 0x110);
static_assert(offsetof(WormTmpWork, localPathRefPos) == 0x120);
static_assert(offsetof(WormTmpWork, rotInterpRatio) == 0x130);
static_assert(offsetof(WormTmpWork, pad134) == 0x134);
static_assert(offsetof(WormTmpWork, forwardDir) == 0x140);
static_assert(offsetof(WormTmpWork, forwardTurn) == 0x150);
static_assert(offsetof(WormTmpWork, forwardPitch) == 0x154);
static_assert(offsetof(WormTmpWork, targetTurn) == 0x158);
static_assert(offsetof(WormTmpWork, targetPitch) == 0x15C);
static_assert(offsetof(WormTmpWork, rotAngleLimit) == 0x160);
static_assert(offsetof(WormTmpWork, nearTarget) == 0x164);
static_assert(offsetof(WormTmpWork, grounded) == 0x168);

// updateHorseCtrlWork's temporary at sp+16 (s3); its next local is at sp+384, so it spans at most 0x170. No sizeof
// assert.
struct HorseTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<HorseCtrlWork> horseCtrlWork;
    float localTargetDir[4];     // guess
    float localBisectDir[4];     // guess
    float localPathDir[4];       // guess
    float localAttainPos[4];     // guess
    float localSelfPos[4];       // guess
    float attainPos[4];          // guess
    float targetDirAngle;        // guess
    float pathDirAngle;          // guess
    float bisectTurnAngle;       // guess
    float attainDist;            // guess
    float speedXZ;               // guess
    std::uint32_t hasAttainDir;  // guess
    std::uint8_t pad148[0x8];
    float attainDir[4];    // guess
    float motionDirAngle;  // guess
};
static_assert(offsetof(HorseTmpWork, base) == 0x0);
static_assert(offsetof(HorseTmpWork, horseCtrlWork) == 0xCC);
static_assert(offsetof(HorseTmpWork, localTargetDir) == 0xD0);
static_assert(offsetof(HorseTmpWork, localBisectDir) == 0xE0);
static_assert(offsetof(HorseTmpWork, localPathDir) == 0xF0);
static_assert(offsetof(HorseTmpWork, localAttainPos) == 0x100);
static_assert(offsetof(HorseTmpWork, localSelfPos) == 0x110);
static_assert(offsetof(HorseTmpWork, attainPos) == 0x120);
static_assert(offsetof(HorseTmpWork, targetDirAngle) == 0x130);
static_assert(offsetof(HorseTmpWork, pathDirAngle) == 0x134);
static_assert(offsetof(HorseTmpWork, bisectTurnAngle) == 0x138);
static_assert(offsetof(HorseTmpWork, attainDist) == 0x13C);
static_assert(offsetof(HorseTmpWork, speedXZ) == 0x140);
static_assert(offsetof(HorseTmpWork, hasAttainDir) == 0x144);
static_assert(offsetof(HorseTmpWork, pad148) == 0x148);
static_assert(offsetof(HorseTmpWork, attainDir) == 0x150);
static_assert(offsetof(HorseTmpWork, motionDirAngle) == 0x160);

// updateHumanCtrlWork's temporary at sp+0 (s3); its next local is at sp+352, so it spans at most 0x160. No sizeof
// assert. The work at +0xCC has no struct here.
struct HumanTmpWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    BaseMoveTmpWork base;
    Ptr32<std::uint8_t> humanCtrlWork;
    float localTargetDir[4];     // guess
    float localBisectDir[4];     // guess
    float localPathDir[4];       // guess
    float localAttainPos[4];     // guess
    float localSelfPos[4];       // guess
    float attainPos[4];          // guess
    float targetDirAngle;        // guess
    float pathDirAngle;          // guess
    float bisectTurnAngle;       // guess
    float attainDist;            // guess
    float speedXZ;               // guess
    std::uint32_t hasAttainDir;  // guess
    std::uint8_t pad148[0x8];
    float attainDir[4];  // guess
};
static_assert(offsetof(HumanTmpWork, base) == 0x0);
static_assert(offsetof(HumanTmpWork, humanCtrlWork) == 0xCC);
static_assert(offsetof(HumanTmpWork, localTargetDir) == 0xD0);
static_assert(offsetof(HumanTmpWork, localBisectDir) == 0xE0);
static_assert(offsetof(HumanTmpWork, localPathDir) == 0xF0);
static_assert(offsetof(HumanTmpWork, localAttainPos) == 0x100);
static_assert(offsetof(HumanTmpWork, localSelfPos) == 0x110);
static_assert(offsetof(HumanTmpWork, attainPos) == 0x120);
static_assert(offsetof(HumanTmpWork, targetDirAngle) == 0x130);
static_assert(offsetof(HumanTmpWork, pathDirAngle) == 0x134);
static_assert(offsetof(HumanTmpWork, bisectTurnAngle) == 0x138);
static_assert(offsetof(HumanTmpWork, attainDist) == 0x13C);
static_assert(offsetof(HumanTmpWork, speedXZ) == 0x140);
static_assert(offsetof(HumanTmpWork, hasAttainDir) == 0x144);
static_assert(offsetof(HumanTmpWork, pad148) == 0x148);
static_assert(offsetof(HumanTmpWork, attainDir) == 0x150);

}  // namespace gamecore
