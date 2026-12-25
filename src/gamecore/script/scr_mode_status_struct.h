#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// The sheet records updateScriptDataSystem walks, named by their NICO.DAT type exports. Sizes and
// reference offsets: `python tools/list_nico_sheet_types.py --retail` (word 3 is the record size).
namespace gamecore {

struct SCRFixStatus {
    std::uint32_t userPathExMode;     // guess
    std::uint32_t gpSelectMode;       // guess
    std::uint32_t gpReferencePathEx;  // guess
    std::uint32_t createTempAttain;   // guess
    ::kernel::ps2mem::BackRef<void>
        attackTable;  // setAttackHeadDataFormNowMode's SCRDataCtrlWork::attackTable; 0 in every record watched  // guess
    ::kernel::ps2mem::BackRef<void> attackHeadCondition;  // guess
    ::kernel::ps2mem::BackRef<void> attainRange;          // guess
    ::kernel::ps2mem::BackRef<void> perceptionParam;      // guess
    ::kernel::ps2mem::BackRef<void> gazeStatus;           // guess
};
static_assert(offsetof(SCRFixStatus, userPathExMode) == 0x0);
static_assert(offsetof(SCRFixStatus, gpSelectMode) == 0x4);
static_assert(offsetof(SCRFixStatus, gpReferencePathEx) == 0x8);
static_assert(offsetof(SCRFixStatus, createTempAttain) == 0xC);
static_assert(offsetof(SCRFixStatus, attackTable) == 0x10);
static_assert(offsetof(SCRFixStatus, attackHeadCondition) == 0x14);
static_assert(offsetof(SCRFixStatus, attainRange) == 0x18);
static_assert(offsetof(SCRFixStatus, perceptionParam) == 0x1C);
static_assert(offsetof(SCRFixStatus, gazeStatus) == 0x20);
static_assert(sizeof(SCRFixStatus) == 36);

struct SCRFastStatus {
    SCRFixStatus base;
    std::uint32_t exec;                          // guess
    std::uint32_t attainMode;                    // guess
    std::uint32_t dash;                          // guess
    std::uint32_t finalAttainWalk;               // guess
    float allowMaxSpeed;                         // guess
    std::uint32_t back;                          // guess
    std::uint32_t notFastTurn;                   // guess
    std::uint32_t runStopTurn;                   // guess
    float runStopTurnAngle;                      // guess
    std::uint32_t walkStopTurn;                  // guess
    std::uint32_t curveCollision;                // guess
    ::kernel::ps2mem::BackRef<void> backVolume;  // guess
};
static_assert(offsetof(SCRFastStatus, exec) == 0x24);
static_assert(offsetof(SCRFastStatus, attainMode) == 0x28);
static_assert(offsetof(SCRFastStatus, dash) == 0x2C);
static_assert(offsetof(SCRFastStatus, finalAttainWalk) == 0x30);
static_assert(offsetof(SCRFastStatus, allowMaxSpeed) == 0x34);
static_assert(offsetof(SCRFastStatus, back) == 0x38);
static_assert(offsetof(SCRFastStatus, notFastTurn) == 0x3C);
static_assert(offsetof(SCRFastStatus, runStopTurn) == 0x40);
static_assert(offsetof(SCRFastStatus, runStopTurnAngle) == 0x44);
static_assert(offsetof(SCRFastStatus, walkStopTurn) == 0x48);
static_assert(offsetof(SCRFastStatus, curveCollision) == 0x4C);
static_assert(offsetof(SCRFastStatus, backVolume) == 0x50);
static_assert(sizeof(SCRFastStatus) == 84);

struct SCRSlowStatus {
    SCRFixStatus base;
    std::uint32_t exec;                           // guess
    std::uint32_t attainMode;                     // guess
    std::uint32_t motScaleMax;                    // guess
    float attainRadDeg;                           // guess
    std::uint32_t dash;                           // guess
    std::uint32_t moveMode;                       // guess
    ::kernel::ps2mem::BackRef<void> backVolume;   // guess
    ::kernel::ps2mem::BackRef<void> slideVolume;  // guess
    std::uint32_t stabilizeY;                     // guess
    std::uint32_t guardMode;                      // guess
};
static_assert(offsetof(SCRSlowStatus, exec) == 0x24);
static_assert(offsetof(SCRSlowStatus, attainMode) == 0x28);
static_assert(offsetof(SCRSlowStatus, motScaleMax) == 0x2C);
static_assert(offsetof(SCRSlowStatus, attainRadDeg) == 0x30);
static_assert(offsetof(SCRSlowStatus, dash) == 0x34);
static_assert(offsetof(SCRSlowStatus, moveMode) == 0x38);
static_assert(offsetof(SCRSlowStatus, backVolume) == 0x3C);
static_assert(offsetof(SCRSlowStatus, slideVolume) == 0x40);
static_assert(offsetof(SCRSlowStatus, stabilizeY) == 0x44);
static_assert(offsetof(SCRSlowStatus, guardMode) == 0x48);
static_assert(sizeof(SCRSlowStatus) == 76);

struct SCRBirdStatus {
    SCRFixStatus base;
    std::uint32_t exec;         // guess
    std::uint32_t attainMode;   // guess
    float thrustAccel;          // guess
    float gravityAccel;         // guess
    float dragCoff;             // guess
    float brakeDragCoff;        // guess
    float minSpeed;             // guess
    float levelMinSpeed;        // guess
    float maxPitchRateDeg;      // guess
    float maxTurnRateDeg;       // guess
    float turnRollRatio;        // guess
    float rotInterpTime;        // guess
    std::uint32_t routeAttack;  // guess
    std::uint32_t hoverAttack;  // guess
    std::uint32_t flapWing;     // guess
    std::uint32_t hovering;     // guess
};
static_assert(offsetof(SCRBirdStatus, exec) == 0x24);
static_assert(offsetof(SCRBirdStatus, attainMode) == 0x28);
static_assert(offsetof(SCRBirdStatus, thrustAccel) == 0x2C);
static_assert(offsetof(SCRBirdStatus, gravityAccel) == 0x30);
static_assert(offsetof(SCRBirdStatus, dragCoff) == 0x34);
static_assert(offsetof(SCRBirdStatus, brakeDragCoff) == 0x38);
static_assert(offsetof(SCRBirdStatus, minSpeed) == 0x3C);
static_assert(offsetof(SCRBirdStatus, levelMinSpeed) == 0x40);
static_assert(offsetof(SCRBirdStatus, maxPitchRateDeg) == 0x44);
static_assert(offsetof(SCRBirdStatus, maxTurnRateDeg) == 0x48);
static_assert(offsetof(SCRBirdStatus, turnRollRatio) == 0x4C);
static_assert(offsetof(SCRBirdStatus, rotInterpTime) == 0x50);
static_assert(offsetof(SCRBirdStatus, routeAttack) == 0x54);
static_assert(offsetof(SCRBirdStatus, hoverAttack) == 0x58);
static_assert(offsetof(SCRBirdStatus, flapWing) == 0x5C);
static_assert(offsetof(SCRBirdStatus, hovering) == 0x60);
static_assert(sizeof(SCRBirdStatus) == 100);

struct SCRBird2Status {
    SCRFixStatus base;
    std::uint32_t exec;             // guess
    std::uint32_t attainMode;       // guess
    std::uint32_t attainPlayerObj;  // guess
};
static_assert(offsetof(SCRBird2Status, exec) == 0x24);
static_assert(offsetof(SCRBird2Status, attainMode) == 0x28);
static_assert(offsetof(SCRBird2Status, attainPlayerObj) == 0x2C);
static_assert(sizeof(SCRBird2Status) == 48);

struct SCRWormStatus {
    SCRFixStatus base;
    std::uint32_t exec;                // guess
    std::uint32_t attainMode;          // guess
    float attainSpeed;                 // guess
    float attackParam;                 // guess
    std::uint32_t offsetMode;          // guess
    float offsetParam0;                // guess
    float offsetParam1;                // guess
    float worldPitchLimitLowerDeg;     // guess
    float worldPitchLimitUpperDeg;     // guess
    float rotInterp;                   // guess
    float rotLimitDeg;                 // guess
    float fallGravCoff;                // guess
    float maxFallSpeed;                // guess
    std::uint32_t groundFrictionCoff;  // guess
    std::uint32_t underFrictionCoff;   // guess
    std::uint32_t chkKeepHit;          // guess
    std::uint32_t selfEvasionUp;       // guess
    float ikNodeLimit;                 // guess
    float ikBankInterpSec;             // guess
    float ikBoundDynamics0;            // guess
    float ikBoundDynamics1;            // guess
    float ikBoundDynamics2;            // guess
};
static_assert(offsetof(SCRWormStatus, exec) == 0x24);
static_assert(offsetof(SCRWormStatus, attainMode) == 0x28);
static_assert(offsetof(SCRWormStatus, attainSpeed) == 0x2C);
static_assert(offsetof(SCRWormStatus, attackParam) == 0x30);
static_assert(offsetof(SCRWormStatus, offsetMode) == 0x34);
static_assert(offsetof(SCRWormStatus, offsetParam0) == 0x38);
static_assert(offsetof(SCRWormStatus, offsetParam1) == 0x3C);
static_assert(offsetof(SCRWormStatus, worldPitchLimitLowerDeg) == 0x40);
static_assert(offsetof(SCRWormStatus, worldPitchLimitUpperDeg) == 0x44);
static_assert(offsetof(SCRWormStatus, rotInterp) == 0x48);
static_assert(offsetof(SCRWormStatus, rotLimitDeg) == 0x4C);
static_assert(offsetof(SCRWormStatus, fallGravCoff) == 0x50);
static_assert(offsetof(SCRWormStatus, maxFallSpeed) == 0x54);
static_assert(offsetof(SCRWormStatus, groundFrictionCoff) == 0x58);
static_assert(offsetof(SCRWormStatus, underFrictionCoff) == 0x5C);
static_assert(offsetof(SCRWormStatus, chkKeepHit) == 0x60);
static_assert(offsetof(SCRWormStatus, selfEvasionUp) == 0x64);
static_assert(offsetof(SCRWormStatus, ikNodeLimit) == 0x68);
static_assert(offsetof(SCRWormStatus, ikBankInterpSec) == 0x6C);
static_assert(offsetof(SCRWormStatus, ikBoundDynamics0) == 0x70);
static_assert(offsetof(SCRWormStatus, ikBoundDynamics1) == 0x74);
static_assert(offsetof(SCRWormStatus, ikBoundDynamics2) == 0x78);
static_assert(sizeof(SCRWormStatus) == 124);

struct SCRHorseStatus {
    SCRFixStatus base;
    std::uint32_t exec;               // guess
    std::uint32_t attainMode;         // guess
    std::uint32_t dash;               // guess
    std::uint32_t finalAttainWalk;    // guess
    float allowMaxSpeed;              // guess
    std::uint32_t limitMode;          // guess
    std::uint32_t semiAutomaticCtrl;  // guess
    std::uint32_t playerWayColCheck;  // guess
};
static_assert(offsetof(SCRHorseStatus, exec) == 0x24);
static_assert(offsetof(SCRHorseStatus, attainMode) == 0x28);
static_assert(offsetof(SCRHorseStatus, dash) == 0x2C);
static_assert(offsetof(SCRHorseStatus, finalAttainWalk) == 0x30);
static_assert(offsetof(SCRHorseStatus, allowMaxSpeed) == 0x34);
static_assert(offsetof(SCRHorseStatus, limitMode) == 0x38);
static_assert(offsetof(SCRHorseStatus, semiAutomaticCtrl) == 0x3C);
static_assert(offsetof(SCRHorseStatus, playerWayColCheck) == 0x40);
static_assert(sizeof(SCRHorseStatus) == 68);

struct SCRModeStatus {
    ::kernel::ps2mem::BackRef<void> fixStatus;         // guess
    ::kernel::ps2mem::BackRef<void> orientList;        // guess
    ::kernel::ps2mem::BackRef<void> mainFunc;          // guess
    ::kernel::ps2mem::BackRef<void> mainCtrl;          // guess
    ::kernel::ps2mem::BackRef<void> enterFunc;         // guess
    ::kernel::ps2mem::BackRef<void> enterCtrl;         // guess
    ::kernel::ps2mem::BackRef<void> modeMotion;        // guess
    ::kernel::ps2mem::BackRef<void> exitFunc;          // guess
    ::kernel::ps2mem::BackRef<void> exitCtrl;          // guess
    ::kernel::ps2mem::BackRef<void> exitMotion;        // guess
    ::kernel::ps2mem::BackRef<void> targetAttrVolume;  // guess
    std::uint8_t pad2C[0x4];
};
static_assert(offsetof(SCRModeStatus, fixStatus) == 0x0);
static_assert(offsetof(SCRModeStatus, orientList) == 0x4);
static_assert(offsetof(SCRModeStatus, mainFunc) == 0x8);
static_assert(offsetof(SCRModeStatus, mainCtrl) == 0xC);
static_assert(offsetof(SCRModeStatus, enterFunc) == 0x10);
static_assert(offsetof(SCRModeStatus, enterCtrl) == 0x14);
static_assert(offsetof(SCRModeStatus, modeMotion) == 0x18);
static_assert(offsetof(SCRModeStatus, exitFunc) == 0x1C);
static_assert(offsetof(SCRModeStatus, exitCtrl) == 0x20);
static_assert(offsetof(SCRModeStatus, exitMotion) == 0x24);
static_assert(offsetof(SCRModeStatus, targetAttrVolume) == 0x28);
static_assert(sizeof(SCRModeStatus) == 48);

// The record SCRModeStatus::targetAttrVolume resolves to; its surface goes to CheckCollisionInsideOfSurfaceXZ.
struct SCRTargetAttrVolume {  // guess
    std::uint8_t pad00[0x8];
    std::uint32_t targetAttrSurface;  // guess
};
static_assert(offsetof(SCRTargetAttrVolume, targetAttrSurface) == 0x8);

struct SCRModeOrient {
    ::kernel::ps2mem::BackRef<void> condition;  // guess
    ::kernel::ps2mem::BackRef<void> nextMode;   // guess
    float minLapsedTime;                        // guess
};
static_assert(offsetof(SCRModeOrient, condition) == 0x0);
static_assert(offsetof(SCRModeOrient, nextMode) == 0x4);
static_assert(offsetof(SCRModeOrient, minLapsedTime) == 0x8);
static_assert(sizeof(SCRModeOrient) == 12);

// SCRGazeStatus::gazeTargetKind: what setSCRGazeStatus points the gaze control at; 3..5 take a position,
// which updateScriptDataSystem fills for 4 and 5.
enum SCRGazeTargetKind : std::uint32_t {
    kGazeTargetNone = 0,
    kGazeTargetPlayer = 1,       // the work's playerObj
    kGazeTargetBird = 2,         // bird mode
    kGazeTargetPos = 3,          // a position the owner sets; guess
    kGazeTargetPerception = 4,   // the perception work's position
    kGazeTargetNearBossObj = 5,  // bossGroup's first object within the active boss's playerNearDist, else the player
};

struct SCRGazeStatus {
    std::uint32_t exec;                            // setExecGazeCtrlWork  // guess
    float goingAngle;                              // setGoingAngleGazeIKWork  // guess
    float nextDist;                                // setNextDistGazeCtrlWork  // guess
    std::uint32_t gazeTargetKind;                  // guess
    std::uint32_t viewJudge;                       // setViewJudgeGazeCtrlWork  // guess
    std::uint32_t execRootQuat;                    // setExecRootQuatGazeIKWork  // guess
    float limitRatioXNeg;                          // setRatioGazeIKWork f13  // guess
    float limitRatioXPos;                          // setRatioGazeIKWork f14  // guess
    float limitRatioY;                             // setRatioGazeIKWork f12  // guess
    float gazeCoff;                                // setGazeCoffGazeCtrlWork  // guess
    ::kernel::ps2mem::BackRef<void> gazeSubParam;  // guess
};
static_assert(offsetof(SCRGazeStatus, exec) == 0x0);
static_assert(offsetof(SCRGazeStatus, goingAngle) == 0x4);
static_assert(offsetof(SCRGazeStatus, nextDist) == 0x8);
static_assert(offsetof(SCRGazeStatus, gazeTargetKind) == 0xC);
static_assert(offsetof(SCRGazeStatus, viewJudge) == 0x10);
static_assert(offsetof(SCRGazeStatus, execRootQuat) == 0x14);
static_assert(offsetof(SCRGazeStatus, limitRatioXNeg) == 0x18);
static_assert(offsetof(SCRGazeStatus, limitRatioXPos) == 0x1C);
static_assert(offsetof(SCRGazeStatus, limitRatioY) == 0x20);
static_assert(offsetof(SCRGazeStatus, gazeCoff) == 0x24);
static_assert(offsetof(SCRGazeStatus, gazeSubParam) == 0x28);
static_assert(sizeof(SCRGazeStatus) == 44);

struct ScriptCtrlDef {
    std::uint32_t label;      // guess
    std::uint32_t statusBit;  // guess
    std::uint32_t
        statusBitMode;  // 1: a set statusBit passes the control row; 2 (the prohibit controls): it fails  // guess
};
static_assert(offsetof(ScriptCtrlDef, label) == 0x0);
static_assert(offsetof(ScriptCtrlDef, statusBit) == 0x4);
static_assert(offsetof(ScriptCtrlDef, statusBitMode) == 0x8);
// ScriptCtrlDef::statusBitMode as charactrl_enqueue, predict_motion_orient, checkScriptControlDef and the collision
// subtask read it: 2 fails the row while statusBit is set; every other value passes it only then.
enum ScriptCtrlStatusBitMode : std::uint32_t {
    kScrCtrlStatusRequire = 1,
    kScrCtrlStatusProhibit = 2,
};
static_assert(sizeof(ScriptCtrlDef) == 12);

}  // namespace gamecore
