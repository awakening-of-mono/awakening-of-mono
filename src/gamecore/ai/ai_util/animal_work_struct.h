#pragma once

#include <cstddef>
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"
#include "edit_work_init_data_struct.h"

// The small-animal AI work behind script character container +0x1200 (RETAIL). Every kind starts with
// AnimalWork + AnimalOptimize; the tail is per kind.
namespace gamecore {

struct UserPathWork;

enum AnimalKind : std::int32_t {  // guess
    kAnimalKiteMino = 0,          // guess
    kAnimalKite = 1,              // guess
    kAnimalLizard = 2,            // guess
    kAnimalNamazu = 3,            // guess
    kAnimalBat = 4,               // guess
    kAnimalLizardTail = 5,        // guess
    kAnimalKiteAdvertise = 6,     // guess
    kAnimalKame = 7,              // guess
    kAnimalKiteSpecial = 8,       // guess
};

// AI_InitAnimalWork. +0x04 / +0x08 are the group keys a kite compares with its group members'.
struct AnimalWork {
    std::int32_t type;
    std::int32_t group04;
    std::int32_t group08;
    std::int32_t skipMotionTime;  // retail stores zero only  // guess
    std::int32_t param;
};
static_assert(offsetof(AnimalWork, type) == 0x00);
static_assert(offsetof(AnimalWork, group04) == 0x04);
static_assert(offsetof(AnimalWork, group08) == 0x08);
static_assert(offsetof(AnimalWork, skipMotionTime) == 0x0C);
static_assert(offsetof(AnimalWork, param) == 0x10);
static_assert(sizeof(AnimalWork) == 0x14);

// AI_InitAnimalOptimize, at animal work +0x14.
struct AnimalOptimize {
    std::int32_t active;
    float distance;
    float screenRadius;  // AI_OptFloatFrameSample's GetScreenRadius result, compared with distance  // guess
};
static_assert(offsetof(AnimalOptimize, active) == 0x00);
static_assert(offsetof(AnimalOptimize, distance) == 0x04);
static_assert(offsetof(AnimalOptimize, screenRadius) == 0x08);
static_assert(sizeof(AnimalOptimize) == 0xC);

// Kite_InitKitePathPoint. +0x10 / +0x18 are the pair Kite_CmpPathPoint compares.
struct KitePathPoint {
    float pos[4];
    std::int32_t pointIdx;
    std::int32_t action;
    std::int32_t areaType;
    std::uint8_t pad1C[0x4];
};
static_assert(offsetof(KitePathPoint, pos) == 0x00);
static_assert(offsetof(KitePathPoint, pointIdx) == 0x10);
static_assert(offsetof(KitePathPoint, action) == 0x14);
static_assert(offsetof(KitePathPoint, areaType) == 0x18);
static_assert(sizeof(KitePathPoint) == 0x20);

// Kite_InitEventCheck / Kite_StartEventCheck / Kite_EndEventCheck / Kite_ResetEventFrameCheck.
struct KiteEventCheck {
    std::int32_t eventId;
    std::int32_t ended;
    std::int32_t started;
    std::int32_t endedThisFrame;
};
static_assert(offsetof(KiteEventCheck, eventId) == 0x00);
static_assert(offsetof(KiteEventCheck, ended) == 0x04);
static_assert(offsetof(KiteEventCheck, started) == 0x08);
static_assert(offsetof(KiteEventCheck, endedThisFrame) == 0x0C);
static_assert(sizeof(KiteEventCheck) == 0x10);

// AI_GetSmallAnimalAIParam: the source position and its relation to a target.
struct SmallAnimalAIParam {
    float pos[4];
    float quat[4];
    float dir[4];
    float dirXZ[4];
    float dist;
    float distXZ;
    float dY;
    float dirDot;
    float dirXZDot;
    std::uint8_t pad54[0xC];
};
static_assert(offsetof(SmallAnimalAIParam, pos) == 0x00);
static_assert(offsetof(SmallAnimalAIParam, quat) == 0x10);
static_assert(offsetof(SmallAnimalAIParam, dir) == 0x20);
static_assert(offsetof(SmallAnimalAIParam, dirXZ) == 0x30);
static_assert(offsetof(SmallAnimalAIParam, dist) == 0x40);
static_assert(offsetof(SmallAnimalAIParam, distXZ) == 0x44);
static_assert(offsetof(SmallAnimalAIParam, dY) == 0x48);
static_assert(offsetof(SmallAnimalAIParam, dirDot) == 0x4C);
static_assert(offsetof(SmallAnimalAIParam, dirXZDot) == 0x50);
static_assert(sizeof(SmallAnimalAIParam) == 0x60);

// AI_InitAnimalLayout / AI_SetAnimalLayout / Kite_SetAnimalLayout.
struct AnimalLayout {
    float pos[4];
    float radius;
    float halfHeight;
};
static_assert(offsetof(AnimalLayout, pos) == 0x00);
static_assert(offsetof(AnimalLayout, radius) == 0x10);
static_assert(offsetof(AnimalLayout, halfHeight) == 0x14);
static_assert(sizeof(AnimalLayout) == 0x18);

// Kite_InitKitePathWork: the fields AI_UpdateChildPathWork reads at +0x10..+0xF0, those
// AI_UpdateLeaderPathWork reads at +0x120..+0x1E8. Embedded at kite +0x370 and bat +0x280.
struct KitePathWork {
    std::int32_t animalId;
    std::int32_t userPathId;
    std::uint8_t pad08[0x8];
    KitePathPoint childPoints[6];
    float childOfs[4];
    float childRadius;
    float childHeight;
    std::int32_t childArrived;
    std::int32_t pointArrived;  // guess
    std::int32_t childObj;
    std::uint8_t padF4[0xC];
    AnimalLayout layout;
    std::uint8_t pad118[0x8];
    KitePathPoint leaderPoints[4];
    float leaderOfs[4];
    float leaderRadius;
    float leaderHeight;
    std::int32_t leaderArrived;
    std::int32_t eventIds[10];
    std::int32_t gridCell;  // guess
    std::int32_t leaderObj;
    std::uint8_t pad1EC[0x4];
    AnimalLayout specialLayout;
    std::uint8_t pad208[0x8];
};
static_assert(offsetof(KitePathWork, animalId) == 0x000);
static_assert(offsetof(KitePathWork, userPathId) == 0x004);
static_assert(offsetof(KitePathWork, childPoints) == 0x010);
static_assert(offsetof(KitePathWork, childOfs) == 0x0D0);
static_assert(offsetof(KitePathWork, childRadius) == 0x0E0);
static_assert(offsetof(KitePathWork, childHeight) == 0x0E4);
static_assert(offsetof(KitePathWork, childArrived) == 0x0E8);
static_assert(offsetof(KitePathWork, pointArrived) == 0x0EC);
static_assert(offsetof(KitePathWork, childObj) == 0x0F0);
static_assert(offsetof(KitePathWork, layout) == 0x100);
static_assert(offsetof(KitePathWork, leaderPoints) == 0x120);
static_assert(offsetof(KitePathWork, leaderOfs) == 0x1A0);
static_assert(offsetof(KitePathWork, leaderRadius) == 0x1B0);
static_assert(offsetof(KitePathWork, leaderHeight) == 0x1B4);
static_assert(offsetof(KitePathWork, leaderArrived) == 0x1B8);
static_assert(offsetof(KitePathWork, eventIds) == 0x1BC);
static_assert(offsetof(KitePathWork, gridCell) == 0x1E4);
static_assert(offsetof(KitePathWork, leaderObj) == 0x1E8);
static_assert(offsetof(KitePathWork, specialLayout) == 0x1F0);
static_assert(sizeof(KitePathWork) == 0x210);

enum KiteFlockState : std::int32_t {  // guess
    kKiteFlockLeader = 34,            // guess
    kKiteFlockFollower = 35,          // guess
    kKiteFlockOnPlayer = 36,          // guess
};

enum KiteControlMode : std::int32_t {
    kKiteCtrlDefault = 28,
    kKiteCtrlTakeoff = 29,
    kKiteCtrlFly = 30,
    kKiteCtrlSurfing = 31,
    kKiteCtrlLanding = 32,
    kKiteCtrlDeath = 33,
};

// KiteWork::subState in kKiteModeNearPlayer (Kite_UpdateNearPlayerState).
enum KiteNearPlayerState : std::int32_t {
    kKiteNearDone = 0,        // point B reached; approachDone set
    kKiteNearCircle = 1,      // entered by Kite_StartMode; ends when the player leaves the anchor; guess
    kKiteNearOnFoot = 2,      // Kite_JudgeNearPlayerOnFoot; heads for approachGoalPos
    kKiteNearLeave = 3,       // heads for modeGoalPos; guess
    kKiteNearOnHorse = 5,     // Kite_JudgeNearPlayerOnHorse
    kKiteNearLeaveHorse = 6,  // Kite_JudgeLeaveNearPlayerOnHorse; heads for modeGoalPos
};

// KiteWork::moveState / moveRequest / request / prevRequest: driveEntityStateMachine's table 0x40232110,
// aiStateVelocityHandler's entry table 0x40232210, smallKiteScriptCtrlDispatch's 0x40232360. 1, 3, 8, 10..12
// and 17 have no arm in any of them.
enum KiteMoveState : std::int32_t {
    kKiteMoveStand = 0,          // velocity cleared; Stop, or Jump on a Takeoff request; guess
    kKiteMoveTakeoff = 2,        // takeoffVel0 / takeoffForce; accepted on ControlMode_KITE_TAKEOFF
    kKiteMoveFly = 4,            // accepted on ControlMode_KITE_FLY
    kKiteMoveSurf = 5,           // accepted on ControlMode_KITE_SURFING; guess
    kKiteMoveDive = 6,           // diveForce / divePitchScale; accepted on ControlMode_KITE_SURFING
    kKiteMoveFlyToPoint = 7,     // flyForce toward the mode-7 point; guess
    kKiteMoveLandApproach = 9,   // picks a random goal on the floor; guess
    kKiteMoveLandAbort = 13,     // straight back to Fly; guess
    kKiteMoveLand = 14,          // landing spline, then Stand; guess
    kKiteMovePerch = 15,         // collision-fit spline (spline modes 3 / 5); guess
    kKiteMoveLeave = 16,         // flyForce, then Fly; guess
    kKiteMoveDeath = 18,         // entered on ControlMode_KITE_DEATH; every state from here on is dead
    kKiteMoveDeathLandHit = 19,  // ScriptCtrlDef_SCRPlayerAnimalLandHit on the player
    kKiteMoveHold = 20,          // position held, Fly after 10 s; accepted on ControlMode_KITE_FLY; guess
};

// KiteWork::ctrlRequest: the ScriptCtrlDef status smallKiteScriptCtrlDispatch sets (table 0x402323C0).
enum KiteCtrlRequest : std::int32_t {
    kKiteRequestNone = 21,  // sets no status
    kKiteRequestJump = 22,
    kKiteRequestFlapWing = 23,
    kKiteRequestFly = 24,
    kKiteRequestGlide = 25,
    kKiteRequestStop = 26,
    kKiteRequestDeath = 27,
};

// KiteWork::mode; a path point's action names the mode entered at it.
enum KiteMode : std::int32_t {     // guess
    kKiteModePass = 0,             // guess
    kKiteModeCircle = 1,           // guess
    kKiteModeLand2 = 2,            // ends in Rest once the control mode is back to default; guess
    kKiteModeSpline3 = 3,          // ends when the spline finishes; guess
    kKiteModeLand4 = 4,            // guess
    kKiteModeSpline5 = 5,          // guess
    kKiteModeLand6 = 6,            // guess
    kKiteModeNearPlayer = 7,       // guess
    kKiteModeRest = 8,             // guess
    kKiteModeSelectNext = 9,       // takes the pending path point's action; guess
    kKiteModePassSlow = 10,        // guess
    kKiteModeSway = 11,            // guess
    kKiteModeParentedGround = 12,  // Kite_JudgeParentedGround
    kKiteModeParentedSurf = 13,    // Kite_JudgeParentedSurf
    kKiteModeTurn = 14,            // guess
};

// The kite work (kinds 1, 6, 8): _SCRMallocAlign(ptn, 0x920, 0x10) in the three kite starts.
struct KiteWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    AnimalWork animal;
    AnimalOptimize optimize;
    Ptr32<KiteEditWorkInitData> editWorkInitData;
    std::int32_t playerObj;
    std::int32_t leaderObj;
    Ptr32<KiteWork> leaderWork;
    std::uint8_t pad30[0x8];
    std::int32_t isLeader;
    std::int32_t flockState;  // guess
    std::int32_t playerParented;
    std::int32_t wasPlayerParented;  // guess
    std::int32_t selfObj;
    std::uint8_t pad4C[0x4];
    SmallAnimalAIParam playerAIParam;
    SmallAnimalAIParam aiParamB0;
    SmallAnimalAIParam goalAIParam;
    SmallAnimalAIParam curPointAIParam;
    SmallAnimalAIParam goalLineAIParam;
    float forwardAxis[4];
    float forwardFlat[4];
    float invQuat[4];
    std::int32_t controlMode;
    std::int32_t prevControlMode;
    std::int32_t moveState;    // guess
    std::int32_t moveRequest;  // guess
    std::int32_t prevMode;
    std::int32_t mode;
    std::int32_t prevRequest;
    std::int32_t request;
    std::int32_t unused_moveRequestAccepted;  // written, never read; guess
    std::int32_t ctrlRequest;
    std::int32_t surprised;  // guess
    float motionSpeedBonus;
    float moveStateDuration;  // guess
    float moveStateTime;      // guess
    float modeDuration;
    float modeTimer;
    float unused_2A0;   // written, never read
    float pathOfsTime;  // guess
    std::uint8_t pad2A8[0x8];
    float rerollPeriods[4];
    float rerollTimers[4];
    float randomVel[4];  // guess
    float velocity[4];
    float facingDot;
    float turnRate;
    float pitchVelocity;
    float smoothedPitch;
    float targetPitch;
    float pitch;
    float roll;
    float motionSpeedRatio;
    float randomSpeedRatio;    // guess
    float leanSpeedRatio;      // guess
    float paceSpeedRatio;      // guess
    float landMotionTime;      // guess
    std::uint32_t unused_320;  // only zeroed
    float playerSpeed;
    std::uint8_t pad328[0x8];
    float playerPrevPos[4];
    float playerVelocity[4];
    float playerPrevQuat[4];
    Ptr32<UserPathWork> userPathWork;
    std::uint8_t pad364[0xC];
    KitePathWork kitePathWork;
    std::int32_t hasPathPoint;
    std::int32_t ownPath;  // guess
    float goalSlopeCos;
    float goalSlopeSin;
    float goalPos[4];
    float goalFromPos[4];
    float goalNextPos[4];
    float goalLineHitPos[4];
    float pathOfs[4];
    float prevPathOfs[4];
    float homePos[4];
    KitePathPoint curPathPoint;
    KitePathPoint pendingPathPoint;
    KitePathPoint nextPathPoint;
    KitePathPoint pendingNextPathPoint;
    KitePathPoint prevPathPoint;
    KiteEventCheck eventCheck;
    float splineAccelA[4];  // guess
    float splineAccelB[4];  // guess
    float splineAccelC[4];  // guess
    float splineVel0[4];    // guess
    std::uint8_t pad6F0[0x10];
    float splinePos0[4];  // guess
    std::uint8_t pad710[0x20];
    float splineVel[4];    // guess
    float splineDuration;  // guess
    std::uint8_t pad744[0x4];
    float splineAccelAY;  // guess
    float splineAccelBY;  // guess
    float splineAccelCY;  // guess
    std::uint8_t pad754[0xC];
    float goalCornerAngle;
    std::int32_t useRandomGoalPos;
    std::uint8_t pad768[0x8];
    float randomGoalPos[4];
    float modeStartPos[4];
    float modeStartGoalDist;
    std::int32_t circleSide;  // guess
    std::int32_t randomGoalOnFloor;
    float heightCap;
    float groundY;
    std::int32_t groundYValid;
    std::int32_t heightCapLatched;
    float goalRiseVelocity;     // guess
    float goalLowY;             // guess
    float goalRise;             // guess
    float landTime;             // guess
    std::int32_t landPointIdx;  // guess
    std::int32_t damageFrames;
    float sightRadius;  // guess
    std::int32_t checkImpact;
    std::uint8_t surprisedArea[0x14];
    union {
        std::uint8_t bytes7E0[0xC0];
        struct {
            std::int32_t subState;      // guess
            std::int32_t prevSubState;  // guess
            std::int32_t approachDone;  // guess
            float approachTime;         // guess
            float circleTime;           // guess
            float goalRearmTime;        // Kite_UpdateNearPlayerGoal re-arms the goal past 5 s  // guess
            float velocityScale;        // guess
            float smoothedPlayerSpeed;
            float playerTurnRate;
            std::int32_t goalProbeDone;  // guess
            std::int32_t goalPathClear;  // guess
            std::uint8_t pad80C[0x4];
            AnimalLayout layout810;
            std::uint8_t pad828[0x8];
            float approachGoalPos[4];  // guess
            float randomDir[4];        // guess
            float modeGoalPos[4];      // guess
            float modeGoalFromPos[4];  // guess
            float modeGoalNextPos[4];  // guess
            float probeHitPosA[4];     // guess
            float probeHitPosB[4];     // guess
        };
    };
    union {
        std::uint8_t bytes8A0[0x80];
        struct {
            float swayOffsetX;  // guess
            float swayOffsetY;  // guess
            std::uint8_t pad8A8[0x10];
            float swayVelX;               // guess
            float swayVelY;               // guess
            float swayTargetVelX;         // guess
            float swayTargetVelY;         // guess
            float velXRerollTimer;        // guess
            float velYRerollTimer;        // guess
            float velXRerollPeriod;       // guess
            float velYRerollPeriod;       // guess
            std::int32_t velXRerollSign;  // guess
            std::int32_t velYRerollSign;  // guess
            float swayBank;               // guess
            float smoothedRoll;
            std::uint8_t pad8E8[0x8];
            float swayOffset[4];       // guess
            float swayDriftX;          // guess
            float swayDriftY;          // guess
            float swayCorrectionX;     // guess
            float swayCorrectionY;     // guess
            float swayCorrectionVelX;  // guess
            float swayCorrectionVelY;  // guess
            std::uint8_t pad918[0x8];
        };
    };
};
static_assert(offsetof(KiteWork, animal) == 0x0);
static_assert(offsetof(KiteWork, optimize) == 0x14);
static_assert(offsetof(KiteWork, editWorkInitData) == 0x20);
static_assert(offsetof(KiteWork, playerObj) == 0x24);
static_assert(offsetof(KiteWork, leaderObj) == 0x28);
static_assert(offsetof(KiteWork, leaderWork) == 0x2C);
static_assert(offsetof(KiteWork, isLeader) == 0x38);
static_assert(offsetof(KiteWork, flockState) == 0x3C);
static_assert(offsetof(KiteWork, playerParented) == 0x40);
static_assert(offsetof(KiteWork, wasPlayerParented) == 0x44);
static_assert(offsetof(KiteWork, selfObj) == 0x48);
static_assert(offsetof(KiteWork, playerAIParam) == 0x50);
static_assert(offsetof(KiteWork, playerAIParam.pos) == 0x50);
static_assert(offsetof(KiteWork, playerAIParam.dist) == 0x90);
static_assert(offsetof(KiteWork, playerAIParam.distXZ) == 0x94);
static_assert(offsetof(KiteWork, playerAIParam.dY) == 0x98);
static_assert(offsetof(KiteWork, playerAIParam.dirXZDot) == 0xA0);
static_assert(offsetof(KiteWork, aiParamB0) == 0xB0);
static_assert(offsetof(KiteWork, goalAIParam) == 0x110);
static_assert(offsetof(KiteWork, goalAIParam.dist) == 0x150);
static_assert(offsetof(KiteWork, goalAIParam.dY) == 0x158);
static_assert(offsetof(KiteWork, curPointAIParam) == 0x170);
static_assert(offsetof(KiteWork, curPointAIParam.dirXZ) == 0x1A0);
static_assert(offsetof(KiteWork, curPointAIParam.dist) == 0x1B0);
static_assert(offsetof(KiteWork, curPointAIParam.distXZ) == 0x1B4);
static_assert(offsetof(KiteWork, curPointAIParam.dY) == 0x1B8);
static_assert(offsetof(KiteWork, curPointAIParam.dirDot) == 0x1BC);
static_assert(offsetof(KiteWork, curPointAIParam.dirXZDot) == 0x1C0);
static_assert(offsetof(KiteWork, goalLineAIParam) == 0x1D0);
static_assert(offsetof(KiteWork, goalLineAIParam.dY) == 0x218);
static_assert(offsetof(KiteWork, forwardAxis) == 0x230);
static_assert(offsetof(KiteWork, forwardFlat) == 0x240);
static_assert(offsetof(KiteWork, invQuat) == 0x250);
static_assert(offsetof(KiteWork, controlMode) == 0x260);
static_assert(offsetof(KiteWork, prevControlMode) == 0x264);
static_assert(offsetof(KiteWork, moveState) == 0x268);
static_assert(offsetof(KiteWork, moveRequest) == 0x26C);
static_assert(offsetof(KiteWork, prevMode) == 0x270);
static_assert(offsetof(KiteWork, mode) == 0x274);
static_assert(offsetof(KiteWork, prevRequest) == 0x278);
static_assert(offsetof(KiteWork, request) == 0x27C);
static_assert(offsetof(KiteWork, unused_moveRequestAccepted) == 0x280);
static_assert(offsetof(KiteWork, ctrlRequest) == 0x284);
static_assert(offsetof(KiteWork, surprised) == 0x288);
static_assert(offsetof(KiteWork, motionSpeedBonus) == 0x28C);
static_assert(offsetof(KiteWork, moveStateDuration) == 0x290);
static_assert(offsetof(KiteWork, moveStateTime) == 0x294);
static_assert(offsetof(KiteWork, modeDuration) == 0x298);
static_assert(offsetof(KiteWork, modeTimer) == 0x29C);
static_assert(offsetof(KiteWork, unused_2A0) == 0x2A0);
static_assert(offsetof(KiteWork, pathOfsTime) == 0x2A4);
static_assert(offsetof(KiteWork, rerollPeriods) == 0x2B0);
static_assert(offsetof(KiteWork, rerollTimers) == 0x2C0);
static_assert(offsetof(KiteWork, randomVel) == 0x2D0);
static_assert(offsetof(KiteWork, velocity) == 0x2E0);
static_assert(offsetof(KiteWork, facingDot) == 0x2F0);
static_assert(offsetof(KiteWork, turnRate) == 0x2F4);
static_assert(offsetof(KiteWork, pitchVelocity) == 0x2F8);
static_assert(offsetof(KiteWork, smoothedPitch) == 0x2FC);
static_assert(offsetof(KiteWork, targetPitch) == 0x300);
static_assert(offsetof(KiteWork, pitch) == 0x304);
static_assert(offsetof(KiteWork, roll) == 0x308);
static_assert(offsetof(KiteWork, motionSpeedRatio) == 0x30C);
static_assert(offsetof(KiteWork, randomSpeedRatio) == 0x310);
static_assert(offsetof(KiteWork, leanSpeedRatio) == 0x314);
static_assert(offsetof(KiteWork, paceSpeedRatio) == 0x318);
static_assert(offsetof(KiteWork, landMotionTime) == 0x31C);
static_assert(offsetof(KiteWork, unused_320) == 0x320);
static_assert(offsetof(KiteWork, playerSpeed) == 0x324);
static_assert(offsetof(KiteWork, playerPrevPos) == 0x330);
static_assert(offsetof(KiteWork, playerVelocity) == 0x340);
static_assert(offsetof(KiteWork, playerPrevQuat) == 0x350);
static_assert(offsetof(KiteWork, userPathWork) == 0x360);
static_assert(offsetof(KiteWork, kitePathWork) == 0x370);
static_assert(offsetof(KiteWork, kitePathWork.animalId) == 0x370);
static_assert(offsetof(KiteWork, kitePathWork.userPathId) == 0x374);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[0]) == 0x380);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[0].pos) == 0x380);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[0].pointIdx) == 0x390);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[0].action) == 0x394);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[0].areaType) == 0x398);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[1]) == 0x3A0);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[1].pos) == 0x3A0);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[1].pointIdx) == 0x3B0);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[1].action) == 0x3B4);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[1].areaType) == 0x3B8);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[4]) == 0x400);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[4].pos) == 0x400);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[4].pointIdx) == 0x410);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[4].action) == 0x414);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[4].areaType) == 0x418);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[5]) == 0x420);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[5].pos) == 0x420);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[5].pointIdx) == 0x430);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[5].action) == 0x434);
static_assert(offsetof(KiteWork, kitePathWork.childPoints[5].areaType) == 0x438);
static_assert(offsetof(KiteWork, kitePathWork.pointArrived) == 0x45C);
static_assert(offsetof(KiteWork, kitePathWork.layout) == 0x470);
static_assert(offsetof(KiteWork, kitePathWork.layout.pos) == 0x470);
static_assert(offsetof(KiteWork, kitePathWork.layout.radius) == 0x480);
static_assert(offsetof(KiteWork, kitePathWork.layout.halfHeight) == 0x484);
static_assert(offsetof(KiteWork, kitePathWork.leaderArrived) == 0x528);
static_assert(offsetof(KiteWork, kitePathWork.specialLayout.pos) == 0x560);
static_assert(offsetof(KiteWork, hasPathPoint) == 0x580);
static_assert(offsetof(KiteWork, ownPath) == 0x584);
static_assert(offsetof(KiteWork, goalSlopeCos) == 0x588);
static_assert(offsetof(KiteWork, goalSlopeSin) == 0x58C);
static_assert(offsetof(KiteWork, goalPos) == 0x590);
static_assert(offsetof(KiteWork, goalFromPos) == 0x5A0);
static_assert(offsetof(KiteWork, goalNextPos) == 0x5B0);
static_assert(offsetof(KiteWork, goalLineHitPos) == 0x5C0);
static_assert(offsetof(KiteWork, pathOfs) == 0x5D0);
static_assert(offsetof(KiteWork, prevPathOfs) == 0x5E0);
static_assert(offsetof(KiteWork, homePos) == 0x5F0);
static_assert(offsetof(KiteWork, curPathPoint) == 0x600);
static_assert(offsetof(KiteWork, curPathPoint.pos) == 0x600);
static_assert(offsetof(KiteWork, curPathPoint.pointIdx) == 0x610);
static_assert(offsetof(KiteWork, curPathPoint.action) == 0x614);
static_assert(offsetof(KiteWork, curPathPoint.areaType) == 0x618);
static_assert(offsetof(KiteWork, pendingPathPoint) == 0x620);
static_assert(offsetof(KiteWork, pendingPathPoint.pos) == 0x620);
static_assert(offsetof(KiteWork, pendingPathPoint.pointIdx) == 0x630);
static_assert(offsetof(KiteWork, pendingPathPoint.action) == 0x634);
static_assert(offsetof(KiteWork, pendingPathPoint.areaType) == 0x638);
static_assert(offsetof(KiteWork, nextPathPoint) == 0x640);
static_assert(offsetof(KiteWork, nextPathPoint.pos) == 0x640);
static_assert(offsetof(KiteWork, nextPathPoint.pointIdx) == 0x650);
static_assert(offsetof(KiteWork, nextPathPoint.action) == 0x654);
static_assert(offsetof(KiteWork, nextPathPoint.areaType) == 0x658);
static_assert(offsetof(KiteWork, pendingNextPathPoint) == 0x660);
static_assert(offsetof(KiteWork, pendingNextPathPoint.pos) == 0x660);
static_assert(offsetof(KiteWork, pendingNextPathPoint.pointIdx) == 0x670);
static_assert(offsetof(KiteWork, pendingNextPathPoint.action) == 0x674);
static_assert(offsetof(KiteWork, pendingNextPathPoint.areaType) == 0x678);
static_assert(offsetof(KiteWork, prevPathPoint) == 0x680);
static_assert(offsetof(KiteWork, prevPathPoint.pos) == 0x680);
static_assert(offsetof(KiteWork, prevPathPoint.pointIdx) == 0x690);
static_assert(offsetof(KiteWork, prevPathPoint.action) == 0x694);
static_assert(offsetof(KiteWork, prevPathPoint.areaType) == 0x698);
static_assert(offsetof(KiteWork, eventCheck) == 0x6A0);
static_assert(offsetof(KiteWork, eventCheck.eventId) == 0x6A0);
static_assert(offsetof(KiteWork, eventCheck.ended) == 0x6A4);
static_assert(offsetof(KiteWork, eventCheck.started) == 0x6A8);
static_assert(offsetof(KiteWork, eventCheck.endedThisFrame) == 0x6AC);
static_assert(offsetof(KiteWork, splineAccelA) == 0x6B0);
static_assert(offsetof(KiteWork, splineAccelB) == 0x6C0);
static_assert(offsetof(KiteWork, splineAccelC) == 0x6D0);
static_assert(offsetof(KiteWork, splineVel0) == 0x6E0);
static_assert(offsetof(KiteWork, splinePos0) == 0x700);
static_assert(offsetof(KiteWork, splineVel) == 0x730);
static_assert(offsetof(KiteWork, splineDuration) == 0x740);
static_assert(offsetof(KiteWork, splineAccelAY) == 0x748);
static_assert(offsetof(KiteWork, splineAccelBY) == 0x74C);
static_assert(offsetof(KiteWork, splineAccelCY) == 0x750);
static_assert(offsetof(KiteWork, goalCornerAngle) == 0x760);
static_assert(offsetof(KiteWork, useRandomGoalPos) == 0x764);
static_assert(offsetof(KiteWork, randomGoalPos) == 0x770);
static_assert(offsetof(KiteWork, modeStartPos) == 0x780);
static_assert(offsetof(KiteWork, modeStartGoalDist) == 0x790);
static_assert(offsetof(KiteWork, circleSide) == 0x794);
static_assert(offsetof(KiteWork, randomGoalOnFloor) == 0x798);
static_assert(offsetof(KiteWork, heightCap) == 0x79C);
static_assert(offsetof(KiteWork, groundY) == 0x7A0);
static_assert(offsetof(KiteWork, groundYValid) == 0x7A4);
static_assert(offsetof(KiteWork, heightCapLatched) == 0x7A8);
static_assert(offsetof(KiteWork, goalRiseVelocity) == 0x7AC);
static_assert(offsetof(KiteWork, goalLowY) == 0x7B0);
static_assert(offsetof(KiteWork, goalRise) == 0x7B4);
static_assert(offsetof(KiteWork, landTime) == 0x7B8);
static_assert(offsetof(KiteWork, landPointIdx) == 0x7BC);
static_assert(offsetof(KiteWork, damageFrames) == 0x7C0);
static_assert(offsetof(KiteWork, sightRadius) == 0x7C4);
static_assert(offsetof(KiteWork, checkImpact) == 0x7C8);
static_assert(offsetof(KiteWork, surprisedArea) == 0x7CC);
static_assert(offsetof(KiteWork, bytes7E0) == 0x7E0);
static_assert(offsetof(KiteWork, subState) == 0x7E0);
static_assert(offsetof(KiteWork, prevSubState) == 0x7E4);
static_assert(offsetof(KiteWork, approachDone) == 0x7E8);
static_assert(offsetof(KiteWork, approachTime) == 0x7EC);
static_assert(offsetof(KiteWork, circleTime) == 0x7F0);
static_assert(offsetof(KiteWork, goalRearmTime) == 0x7F4);
static_assert(offsetof(KiteWork, velocityScale) == 0x7F8);
static_assert(offsetof(KiteWork, smoothedPlayerSpeed) == 0x7FC);
static_assert(offsetof(KiteWork, playerTurnRate) == 0x800);
static_assert(offsetof(KiteWork, goalProbeDone) == 0x804);
static_assert(offsetof(KiteWork, goalPathClear) == 0x808);
static_assert(offsetof(KiteWork, layout810) == 0x810);
static_assert(offsetof(KiteWork, layout810.pos) == 0x810);
static_assert(offsetof(KiteWork, layout810.radius) == 0x820);
static_assert(offsetof(KiteWork, layout810.halfHeight) == 0x824);
static_assert(offsetof(KiteWork, approachGoalPos) == 0x830);
static_assert(offsetof(KiteWork, randomDir) == 0x840);
static_assert(offsetof(KiteWork, modeGoalPos) == 0x850);
static_assert(offsetof(KiteWork, modeGoalFromPos) == 0x860);
static_assert(offsetof(KiteWork, modeGoalNextPos) == 0x870);
static_assert(offsetof(KiteWork, probeHitPosA) == 0x880);
static_assert(offsetof(KiteWork, probeHitPosB) == 0x890);
static_assert(offsetof(KiteWork, bytes8A0) == 0x8A0);
static_assert(offsetof(KiteWork, swayOffsetX) == 0x8A0);
static_assert(offsetof(KiteWork, swayOffsetY) == 0x8A4);
static_assert(offsetof(KiteWork, swayVelX) == 0x8B8);
static_assert(offsetof(KiteWork, swayVelY) == 0x8BC);
static_assert(offsetof(KiteWork, swayTargetVelX) == 0x8C0);
static_assert(offsetof(KiteWork, swayTargetVelY) == 0x8C4);
static_assert(offsetof(KiteWork, velXRerollTimer) == 0x8C8);
static_assert(offsetof(KiteWork, velYRerollTimer) == 0x8CC);
static_assert(offsetof(KiteWork, velXRerollPeriod) == 0x8D0);
static_assert(offsetof(KiteWork, velYRerollPeriod) == 0x8D4);
static_assert(offsetof(KiteWork, velXRerollSign) == 0x8D8);
static_assert(offsetof(KiteWork, velYRerollSign) == 0x8DC);
static_assert(offsetof(KiteWork, swayBank) == 0x8E0);
static_assert(offsetof(KiteWork, smoothedRoll) == 0x8E4);
static_assert(offsetof(KiteWork, swayOffset) == 0x8F0);
static_assert(offsetof(KiteWork, swayDriftX) == 0x900);
static_assert(offsetof(KiteWork, swayDriftY) == 0x904);
static_assert(offsetof(KiteWork, swayCorrectionX) == 0x908);
static_assert(offsetof(KiteWork, swayCorrectionY) == 0x90C);
static_assert(offsetof(KiteWork, swayCorrectionVelX) == 0x910);
static_assert(offsetof(KiteWork, swayCorrectionVelY) == 0x914);
static_assert(sizeof(KiteWork) == 0x920);

enum BatControlMode : std::int32_t {
    kBatCtrlDefault = 12,
    kBatCtrlFly = 13,
    kBatCtrlDeath = 14,
};

// BatWork::state / prevState / request / prevRequest: evaluatePlayerAIState requests, mapActionToStateField
// accepts, the bat AI loop's table 0x40232090 runs. 4 is requested from the RestEvent* fields (area, ceiling
// slope range).
enum BatState : std::int32_t {
    kBatStateRest = 0,    // Fly status once requested to leave; guess
    kBatStateDrop = 1,    // eases the velocity to targetVelocity; accepted on kBatCtrlFly; guess
    kBatStateTurnUp = 2,  // applyQuatRotationLerp; accepted on kBatCtrlFly; guess
    kBatStateFly = 3,     // accepted on kBatCtrlFly; guess
    kBatStateLand = 4,    // timed turn onto the rest surface, then Stop; guess
    kBatStateDamage = 5,  // any damage check; Death status
    kBatStateDead = 6,    // after the damage motion (checkLinkRecordMotionKind); sets no status; guess
};

// BatWork::mode / prevMode and a bat path point's action (dispatchActionByState, updateKiteEventGateState,
// dispatchModeBasedVectorUpdate).
enum BatMode : std::int32_t {
    kBatModePass = 0,         // ends inside the path-check radius; guess
    kBatModeRest = 1,         // RestEventTime*; ends when the leader moves on
    kBatModeWaitAmbush = 2,   // ends on checkObjectProximity (WaitEventDist); guess
    kBatModeWaitAttack = 3,   // ends on checkPlayerProximityAndCollision (AttackEventEndDist); guess
    kBatModeFlyEvent = 4,     // FlyEventTime*; ends when the leader moves on
    kBatModeFlyAmbush = 5,    // FlyEventTime*; ends on checkObjectProximity; guess
    kBatModeAttack = 6,       // ends on checkPlayerProximityAndCollision; guess
    kBatModeWaitDefault = 7,  // takes the point's action once controlMode is kBatCtrlDefault
    kBatModeSelectNext = 8,   // follows the path; takes the pending point's action
};

enum BatCtrlRequest : std::int32_t {  // guess
    kBatRequestNone = 7,              // guess
    kBatRequestFly = 9,               // guess
    kBatRequestStop = 10,             // guess
    kBatRequestDeath = 11,            // guess
};

// The bat work (kind 4): _SCRMallocAlign(ptn, 0x5A0, 0x10) in nico_SmallBatStart. pathPoints is the
// block SmallBat_UpdateLeader copies whole from the leader.
struct BatWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    AnimalWork animal;
    AnimalOptimize optimize;
    Ptr32<BatEditWorkInitData> editWorkInitData;
    std::int32_t playerObj;
    std::int32_t leaderObj;
    std::int32_t isLeader;
    Ptr32<BatWork> leaderWork;
    std::int32_t flockRole;  // guess
    std::uint8_t pad38[0x8];
    SmallAnimalAIParam playerAIParam;
    SmallAnimalAIParam aiParamA0;
    SmallAnimalAIParam aiParam100;
    float upAxis[4];  // guess
    float forwardAxis[4];
    float forwardFlat[4];
    std::int32_t controlMode;
    std::int32_t prevControlMode;
    std::int32_t prevState;
    std::int32_t state;
    std::int32_t prevRequest;
    std::int32_t request;
    std::int32_t prevMode;
    std::int32_t mode;
    std::int32_t stateChanged;
    std::int32_t ctrlRequest;
    float stateDuration;
    float stateTime;  // guess
    float modeDuration;
    float modeTimer;
    float wanderRerollPeriod;  // guess
    float wanderRerollTimer;   // guess
    float wanderTargetTime;    // guess
    std::uint8_t pad1D4[0xC];
    float invQuat[4];
    float wanderTarget[4];
    float prevWanderTarget[4];  // guess
    float targetVelocity[4];    // guess
    float velocity[4];
    std::int32_t wanderTargetActive;  // guess
    float turnRate;
    std::uint8_t pad238[0x8];
    float playerGroundPlane[4];  // guess
    float turnAxis[4];           // guess
    float turnAngle;             // guess
    float turnAccelA;            // guess
    float turnAccelB;            // guess
    std::int32_t playerNearPoint;
    std::int32_t playerNearPointLatch;
    std::int32_t checkImpact;
    Ptr32<void> userPathWork;
    std::uint8_t pad27C[0x4];
    KitePathWork kitePathWork;
    std::int32_t hasPathPoint;
    std::int32_t leftFlock;  // guess
    std::uint8_t pad498[0x8];
    float goalPos[4];
    float goalFromPos[4];
    float goalNextPos[4];
    float wanderOffset[4];
    float homePos[4];
    union {
        std::uint8_t pathPoints[0xA0];
        struct {
            KitePathPoint curPathPoint;
            KitePathPoint pendingPathPoint;
            KitePathPoint nextPathPoint;
            KitePathPoint pendingNextPathPoint;
            KitePathPoint prevPathPoint;
        };
    };
    KiteEventCheck eventCheck;
};
static_assert(offsetof(BatWork, animal) == 0x0);
static_assert(offsetof(BatWork, optimize) == 0x14);
static_assert(offsetof(BatWork, editWorkInitData) == 0x20);
static_assert(offsetof(BatWork, playerObj) == 0x24);
static_assert(offsetof(BatWork, leaderObj) == 0x28);
static_assert(offsetof(BatWork, isLeader) == 0x2C);
static_assert(offsetof(BatWork, leaderWork) == 0x30);
static_assert(offsetof(BatWork, flockRole) == 0x34);
static_assert(offsetof(BatWork, playerAIParam) == 0x40);
static_assert(offsetof(BatWork, playerAIParam.pos) == 0x40);
static_assert(offsetof(BatWork, aiParamA0) == 0xA0);
static_assert(offsetof(BatWork, aiParamA0.dir) == 0xC0);
static_assert(offsetof(BatWork, aiParamA0.dist) == 0xE0);
static_assert(offsetof(BatWork, aiParam100) == 0x100);
static_assert(offsetof(BatWork, aiParam100.dir) == 0x120);
static_assert(offsetof(BatWork, aiParam100.dist) == 0x140);
static_assert(offsetof(BatWork, upAxis) == 0x160);
static_assert(offsetof(BatWork, forwardAxis) == 0x170);
static_assert(offsetof(BatWork, forwardFlat) == 0x180);
static_assert(offsetof(BatWork, controlMode) == 0x190);
static_assert(offsetof(BatWork, prevControlMode) == 0x194);
static_assert(offsetof(BatWork, prevState) == 0x198);
static_assert(offsetof(BatWork, state) == 0x19C);
static_assert(offsetof(BatWork, prevRequest) == 0x1A0);
static_assert(offsetof(BatWork, request) == 0x1A4);
static_assert(offsetof(BatWork, prevMode) == 0x1A8);
static_assert(offsetof(BatWork, mode) == 0x1AC);
static_assert(offsetof(BatWork, stateChanged) == 0x1B0);
static_assert(offsetof(BatWork, ctrlRequest) == 0x1B4);
static_assert(offsetof(BatWork, stateDuration) == 0x1B8);
static_assert(offsetof(BatWork, stateTime) == 0x1BC);
static_assert(offsetof(BatWork, modeDuration) == 0x1C0);
static_assert(offsetof(BatWork, modeTimer) == 0x1C4);
static_assert(offsetof(BatWork, wanderRerollPeriod) == 0x1C8);
static_assert(offsetof(BatWork, wanderRerollTimer) == 0x1CC);
static_assert(offsetof(BatWork, wanderTargetTime) == 0x1D0);
static_assert(offsetof(BatWork, invQuat) == 0x1E0);
static_assert(offsetof(BatWork, wanderTarget) == 0x1F0);
static_assert(offsetof(BatWork, prevWanderTarget) == 0x200);
static_assert(offsetof(BatWork, targetVelocity) == 0x210);
static_assert(offsetof(BatWork, velocity) == 0x220);
static_assert(offsetof(BatWork, wanderTargetActive) == 0x230);
static_assert(offsetof(BatWork, turnRate) == 0x234);
static_assert(offsetof(BatWork, playerGroundPlane) == 0x240);
static_assert(offsetof(BatWork, turnAxis) == 0x250);
static_assert(offsetof(BatWork, turnAngle) == 0x260);
static_assert(offsetof(BatWork, turnAccelA) == 0x264);
static_assert(offsetof(BatWork, turnAccelB) == 0x268);
static_assert(offsetof(BatWork, playerNearPoint) == 0x26C);
static_assert(offsetof(BatWork, playerNearPointLatch) == 0x270);
static_assert(offsetof(BatWork, checkImpact) == 0x274);
static_assert(offsetof(BatWork, userPathWork) == 0x278);
static_assert(offsetof(BatWork, kitePathWork) == 0x280);
static_assert(offsetof(BatWork, kitePathWork.animalId) == 0x280);
static_assert(offsetof(BatWork, kitePathWork.userPathId) == 0x284);
static_assert(offsetof(BatWork, kitePathWork.childPoints[0]) == 0x290);
static_assert(offsetof(BatWork, kitePathWork.childPoints[0].pos) == 0x290);
static_assert(offsetof(BatWork, kitePathWork.childPoints[0].pointIdx) == 0x2A0);
static_assert(offsetof(BatWork, kitePathWork.childPoints[0].action) == 0x2A4);
static_assert(offsetof(BatWork, kitePathWork.childPoints[0].areaType) == 0x2A8);
static_assert(offsetof(BatWork, kitePathWork.childPoints[1]) == 0x2B0);
static_assert(offsetof(BatWork, kitePathWork.childPoints[1].pos) == 0x2B0);
static_assert(offsetof(BatWork, kitePathWork.childPoints[1].pointIdx) == 0x2C0);
static_assert(offsetof(BatWork, kitePathWork.childPoints[1].action) == 0x2C4);
static_assert(offsetof(BatWork, kitePathWork.childPoints[1].areaType) == 0x2C8);
static_assert(offsetof(BatWork, kitePathWork.childPoints[4]) == 0x310);
static_assert(offsetof(BatWork, kitePathWork.childPoints[5]) == 0x330);
static_assert(offsetof(BatWork, kitePathWork.childOfs) == 0x350);
static_assert(offsetof(BatWork, kitePathWork.pointArrived) == 0x36C);
static_assert(offsetof(BatWork, kitePathWork.layout) == 0x380);
static_assert(offsetof(BatWork, hasPathPoint) == 0x490);
static_assert(offsetof(BatWork, leftFlock) == 0x494);
static_assert(offsetof(BatWork, goalPos) == 0x4A0);
static_assert(offsetof(BatWork, goalFromPos) == 0x4B0);
static_assert(offsetof(BatWork, goalNextPos) == 0x4C0);
static_assert(offsetof(BatWork, wanderOffset) == 0x4D0);
static_assert(offsetof(BatWork, homePos) == 0x4E0);
static_assert(offsetof(BatWork, pathPoints) == 0x4F0);
static_assert(offsetof(BatWork, curPathPoint) == 0x4F0);
static_assert(offsetof(BatWork, curPathPoint.pos) == 0x4F0);
static_assert(offsetof(BatWork, curPathPoint.pointIdx) == 0x500);
static_assert(offsetof(BatWork, curPathPoint.action) == 0x504);
static_assert(offsetof(BatWork, curPathPoint.areaType) == 0x508);
static_assert(offsetof(BatWork, pendingPathPoint) == 0x510);
static_assert(offsetof(BatWork, pendingPathPoint.pos) == 0x510);
static_assert(offsetof(BatWork, pendingPathPoint.pointIdx) == 0x520);
static_assert(offsetof(BatWork, pendingPathPoint.action) == 0x524);
static_assert(offsetof(BatWork, pendingPathPoint.areaType) == 0x528);
static_assert(offsetof(BatWork, nextPathPoint) == 0x530);
static_assert(offsetof(BatWork, nextPathPoint.pos) == 0x530);
static_assert(offsetof(BatWork, nextPathPoint.pointIdx) == 0x540);
static_assert(offsetof(BatWork, nextPathPoint.action) == 0x544);
static_assert(offsetof(BatWork, nextPathPoint.areaType) == 0x548);
static_assert(offsetof(BatWork, pendingNextPathPoint) == 0x550);
static_assert(offsetof(BatWork, pendingNextPathPoint.pos) == 0x550);
static_assert(offsetof(BatWork, pendingNextPathPoint.pointIdx) == 0x560);
static_assert(offsetof(BatWork, pendingNextPathPoint.action) == 0x564);
static_assert(offsetof(BatWork, pendingNextPathPoint.areaType) == 0x568);
static_assert(offsetof(BatWork, prevPathPoint) == 0x570);
static_assert(offsetof(BatWork, prevPathPoint.pos) == 0x570);
static_assert(offsetof(BatWork, prevPathPoint.pointIdx) == 0x580);
static_assert(offsetof(BatWork, prevPathPoint.action) == 0x584);
static_assert(offsetof(BatWork, prevPathPoint.areaType) == 0x588);
static_assert(offsetof(BatWork, eventCheck) == 0x590);
static_assert(sizeof(BatWork) == 0x5A0);

enum NamazuControlMode : std::int32_t {
    kNamazuCtrlDefault = 33,
    kNamazuCtrlMove = 34,
    kNamazuCtrlTurn = 35,
    kNamazuCtrlDeath = 37,
};

// NamazuWork::moveState / moveRequest / mode / prevMode: evaluateCharacterActionState requests (table
// 0x40232740), namazuSelectMoveRequest accepts, dispatchMovementStateTransition enters. 5 has no arm.
enum NamazuMoveState : std::int32_t {
    kNamazuMoveSwim = 1,            // SwimOrientTime; chooseMotionFromDirection
    kNamazuMoveReturn = 2,          // left the area's inner radius facing out; guess
    kNamazuMoveRest = 3,            // ActTime / RestOrientTime; Stop
    kNamazuMoveBrake = 4,           // after ActTime; slows down, then Rest; guess
    kNamazuMoveWatch = 6,           // player near and slow (the settle test); guess
    kNamazuMoveFlee = 7,            // player near otherwise; SwimTurnAccel at SwimMotRatioMax; guess
    kNamazuMoveWallTurn = 8,        // obstacle ahead; checkAngularAlignmentAndDispatch; guess
    kNamazuMoveWallTurnNear = 9,    // the same with the player near; guess
    kNamazuMovePlaneRotStart = 10,  // PlaneRotAngleMin/Max tilt; guess
    kNamazuMovePlaneRotEnd = 11,    // planeRotVel back to 0; guess
    kNamazuMoveUpDown = 12,         // UpDownTimeMin/Max
    kNamazuMoveUpDownReverse = 13,  // flips planeRotState; guess
    kNamazuMoveDamage = 14,         // a bow / sound-arrow / impact hit or ControlMode_NAMAZU_DEATH; Death
    kNamazuMoveDead = 15,           // after the damage motion; Death
};

// NamazuWork::turnState / planeRotState (updateVelocityByState, updateVerticalVelocity).
enum NamazuTurnState : std::int32_t {
    kNamazuTurnNone = 16,      // turnVel damps to 0
    kNamazuTurnL = 17,         // the side GoL / FastL pick; turnVel toward +max
    kNamazuTurnR = 18,         // turnVel toward -max
    kNamazuPlaneRotDown = 19,  // picked when dY + halfHeight <= 0; guess
    kNamazuPlaneRotUp = 20,    // guess
    kNamazuTurnGoL = 21,       // set with kNamazuRequestGoL
    kNamazuTurnGoR = 22,       // set with kNamazuRequestGoR
    kNamazuTurnFastL = 23,     // set with kNamazuRequestFastL
    kNamazuTurnFastR = 24,     // set with kNamazuRequestFastR
};

// NamazuWork::nextMotion / motion: the ScriptCtrlDef status updateMotionStateAndScriptCtrl sets (table
// 0x40232840).
enum NamazuCtrlRequest : std::int32_t {
    kNamazuRequestGoF = 26,
    kNamazuRequestStop = 27,
    kNamazuRequestGoL = 28,
    kNamazuRequestGoR = 29,
    kNamazuRequestFastL = 30,
    kNamazuRequestFastR = 31,
    kNamazuRequestDeath = 32,
};

// The namazu work (kind 3): _SCRMallocAlign(ptn, 0x310, 0x10) in nico_SmallNamazuStart.
struct NamazuWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    AnimalWork animal;
    AnimalOptimize optimize;
    AnimalLayout layout;
    std::uint8_t pad38[0x8];
    std::int32_t playerObj;
    std::uint8_t pad44[0xC];
    float objectScale[4];
    float meanScale;  // guess
    Ptr32<NamazuEditWorkInitData> editWorkInitData;
    std::uint8_t pad68[0x8];
    SmallAnimalAIParam playerAIParam;
    SmallAnimalAIParam areaAIParam;  // guess
    float forwardDir[4];             // guess
    float forwardDirXZ[4];           // guess
    std::int32_t controlMode;
    std::int32_t prevControlMode;
    std::int32_t moveState;            // guess
    std::int32_t moveRequest;          // guess
    std::int32_t prevMode;             // guess
    std::int32_t mode;                 // guess
    std::int32_t moveRequestAccepted;  // guess
    std::int32_t nextMotion;           // guess
    std::int32_t turnState;            // guess
    std::int32_t planeRotState;        // guess
    std::int32_t motion;               // guess
    std::int32_t prevMotion;           // guess
    float actTimeLimit;                // guess
    float actTime;                     // guess
    float moveStateDuration;           // guess
    float moveStateTime;               // guess
    float blendRerollPeriod;           // guess
    float blendRerollTimer;            // guess
    float speedRerollTimer;            // guess
    float speedRerollElapsed;          // guess
    float playerSpeed;                 // guess
    float swimDepth;                   // guess
    std::uint8_t pad1A8[0x8];
    float invQuat[4];              // guess
    float localHitVec[4];          // guess
    float localHitDir[4];          // guess
    float hitPos[4];               // guess
    float hitPlane[4];             // guess
    float motionBasicVelocity[4];  // guess
    float velocity[4];             // guess
    float worldVelocity[4];        // guess
    float targetSpeed;             // guess
    float speedRate;               // guess
    float sideDampRate;            // guess
    float turnVel;                 // guess
    std::int32_t unused_240;       // written, never read
    std::int32_t colHit;           // guess
    std::int32_t inWater;          // guess
    float waterSurfaceY;           // guess
    std::uint8_t pad250[0x10];
    float speedScale;          // guess
    float motionSpeedRatio;    // guess
    std::int32_t swimMotion;   // guess
    float planeRotVel;         // guess
    float planeRotAxis[4];     // guess
    float planeRotQuat[4];     // guess
    float planeRotQuatInv[4];  // guess
    float planeRotTargetVel;   // guess
    float planeRotAccelA;      // guess
    float planeRotAccelB;      // guess
    float planeRotVelStart;    // guess
    float speedAccelA;         // guess
    float speedAccelB;         // guess
    float speedStart;          // guess
    float speedRampTime;       // guess
    float sideAccelA;          // guess
    float sideAccelB;          // guess
    float sideStart;           // guess
    float sideRampDelay;       // guess
    std::uint8_t pad2D0[0x18];
    float startAccelA;  // guess
    float startAccelB;  // guess
    float startSpeed;   // guess
    std::int32_t playerParented;
    float speedFactor;            // guess
    float motionSpeedBias;        // guess
    float accelFactor;            // guess
    std::int32_t impactDamageOn;  // guess
    std::uint8_t pad308[0x8];
};
static_assert(offsetof(NamazuWork, animal) == 0x0);
static_assert(offsetof(NamazuWork, optimize) == 0x14);
static_assert(offsetof(NamazuWork, layout) == 0x20);
static_assert(offsetof(NamazuWork, layout.pos) == 0x20);
static_assert(offsetof(NamazuWork, layout.radius) == 0x30);
static_assert(offsetof(NamazuWork, layout.halfHeight) == 0x34);
static_assert(offsetof(NamazuWork, playerObj) == 0x40);
static_assert(offsetof(NamazuWork, objectScale) == 0x50);
static_assert(offsetof(NamazuWork, meanScale) == 0x60);
static_assert(offsetof(NamazuWork, editWorkInitData) == 0x64);
static_assert(offsetof(NamazuWork, playerAIParam) == 0x70);
static_assert(offsetof(NamazuWork, playerAIParam.pos) == 0x70);
static_assert(offsetof(NamazuWork, playerAIParam.quat) == 0x80);
static_assert(offsetof(NamazuWork, playerAIParam.dir) == 0x90);
static_assert(offsetof(NamazuWork, playerAIParam.dirXZ) == 0xA0);
static_assert(offsetof(NamazuWork, playerAIParam.dist) == 0xB0);
static_assert(offsetof(NamazuWork, playerAIParam.distXZ) == 0xB4);
static_assert(offsetof(NamazuWork, playerAIParam.dY) == 0xB8);
static_assert(offsetof(NamazuWork, playerAIParam.dirDot) == 0xBC);
static_assert(offsetof(NamazuWork, playerAIParam.dirXZDot) == 0xC0);
static_assert(offsetof(NamazuWork, areaAIParam) == 0xD0);
static_assert(offsetof(NamazuWork, areaAIParam.pos) == 0xD0);
static_assert(offsetof(NamazuWork, areaAIParam.quat) == 0xE0);
static_assert(offsetof(NamazuWork, areaAIParam.dir) == 0xF0);
static_assert(offsetof(NamazuWork, areaAIParam.dirXZ) == 0x100);
static_assert(offsetof(NamazuWork, areaAIParam.dist) == 0x110);
static_assert(offsetof(NamazuWork, areaAIParam.distXZ) == 0x114);
static_assert(offsetof(NamazuWork, areaAIParam.dY) == 0x118);
static_assert(offsetof(NamazuWork, areaAIParam.dirDot) == 0x11C);
static_assert(offsetof(NamazuWork, areaAIParam.dirXZDot) == 0x120);
static_assert(offsetof(NamazuWork, forwardDir) == 0x130);
static_assert(offsetof(NamazuWork, forwardDirXZ) == 0x140);
static_assert(offsetof(NamazuWork, controlMode) == 0x150);
static_assert(offsetof(NamazuWork, prevControlMode) == 0x154);
static_assert(offsetof(NamazuWork, moveState) == 0x158);
static_assert(offsetof(NamazuWork, moveRequest) == 0x15C);
static_assert(offsetof(NamazuWork, prevMode) == 0x160);
static_assert(offsetof(NamazuWork, mode) == 0x164);
static_assert(offsetof(NamazuWork, moveRequestAccepted) == 0x168);
static_assert(offsetof(NamazuWork, nextMotion) == 0x16C);
static_assert(offsetof(NamazuWork, turnState) == 0x170);
static_assert(offsetof(NamazuWork, planeRotState) == 0x174);
static_assert(offsetof(NamazuWork, motion) == 0x178);
static_assert(offsetof(NamazuWork, prevMotion) == 0x17C);
static_assert(offsetof(NamazuWork, actTimeLimit) == 0x180);
static_assert(offsetof(NamazuWork, actTime) == 0x184);
static_assert(offsetof(NamazuWork, moveStateDuration) == 0x188);
static_assert(offsetof(NamazuWork, moveStateTime) == 0x18C);
static_assert(offsetof(NamazuWork, blendRerollPeriod) == 0x190);
static_assert(offsetof(NamazuWork, blendRerollTimer) == 0x194);
static_assert(offsetof(NamazuWork, speedRerollTimer) == 0x198);
static_assert(offsetof(NamazuWork, speedRerollElapsed) == 0x19C);
static_assert(offsetof(NamazuWork, playerSpeed) == 0x1A0);
static_assert(offsetof(NamazuWork, swimDepth) == 0x1A4);
static_assert(offsetof(NamazuWork, invQuat) == 0x1B0);
static_assert(offsetof(NamazuWork, localHitVec) == 0x1C0);
static_assert(offsetof(NamazuWork, localHitDir) == 0x1D0);
static_assert(offsetof(NamazuWork, hitPos) == 0x1E0);
static_assert(offsetof(NamazuWork, hitPlane) == 0x1F0);
static_assert(offsetof(NamazuWork, motionBasicVelocity) == 0x200);
static_assert(offsetof(NamazuWork, velocity) == 0x210);
static_assert(offsetof(NamazuWork, worldVelocity) == 0x220);
static_assert(offsetof(NamazuWork, targetSpeed) == 0x230);
static_assert(offsetof(NamazuWork, speedRate) == 0x234);
static_assert(offsetof(NamazuWork, sideDampRate) == 0x238);
static_assert(offsetof(NamazuWork, turnVel) == 0x23C);
static_assert(offsetof(NamazuWork, unused_240) == 0x240);
static_assert(offsetof(NamazuWork, colHit) == 0x244);
static_assert(offsetof(NamazuWork, inWater) == 0x248);
static_assert(offsetof(NamazuWork, waterSurfaceY) == 0x24C);
static_assert(offsetof(NamazuWork, speedScale) == 0x260);
static_assert(offsetof(NamazuWork, motionSpeedRatio) == 0x264);
static_assert(offsetof(NamazuWork, swimMotion) == 0x268);
static_assert(offsetof(NamazuWork, planeRotVel) == 0x26C);
static_assert(offsetof(NamazuWork, planeRotAxis) == 0x270);
static_assert(offsetof(NamazuWork, planeRotQuat) == 0x280);
static_assert(offsetof(NamazuWork, planeRotQuatInv) == 0x290);
static_assert(offsetof(NamazuWork, planeRotTargetVel) == 0x2A0);
static_assert(offsetof(NamazuWork, planeRotAccelA) == 0x2A4);
static_assert(offsetof(NamazuWork, planeRotAccelB) == 0x2A8);
static_assert(offsetof(NamazuWork, planeRotVelStart) == 0x2AC);
static_assert(offsetof(NamazuWork, speedAccelA) == 0x2B0);
static_assert(offsetof(NamazuWork, speedAccelB) == 0x2B4);
static_assert(offsetof(NamazuWork, speedStart) == 0x2B8);
static_assert(offsetof(NamazuWork, speedRampTime) == 0x2BC);
static_assert(offsetof(NamazuWork, sideAccelA) == 0x2C0);
static_assert(offsetof(NamazuWork, sideAccelB) == 0x2C4);
static_assert(offsetof(NamazuWork, sideStart) == 0x2C8);
static_assert(offsetof(NamazuWork, sideRampDelay) == 0x2CC);
static_assert(offsetof(NamazuWork, startAccelA) == 0x2E8);
static_assert(offsetof(NamazuWork, startAccelB) == 0x2EC);
static_assert(offsetof(NamazuWork, startSpeed) == 0x2F0);
static_assert(offsetof(NamazuWork, playerParented) == 0x2F4);
static_assert(offsetof(NamazuWork, speedFactor) == 0x2F8);
static_assert(offsetof(NamazuWork, motionSpeedBias) == 0x2FC);
static_assert(offsetof(NamazuWork, accelFactor) == 0x300);
static_assert(offsetof(NamazuWork, impactDamageOn) == 0x304);
static_assert(sizeof(NamazuWork) == 0x310);

enum MinoKiteState : std::int32_t {      // guess
    kMinoKiteStateWait = 0,              // guess
    kMinoKiteStateTakeoff = 1,           // guess
    kMinoKiteStateFly = 2,               // guess
    kMinoKiteStateSurf = 3,              // guess
    kMinoKiteStateRise = 4,              // the target above the height range; aiMinoKiteMotionCompute; guess
    kMinoKiteStateBossDeath = 5,         // guess
    kMinoKiteStateBossDeathArrived = 6,  // guess
};

enum MinoKiteControlMode : std::int32_t {
    kMinoKiteCtrlDefault = 13,
    kMinoKiteCtrlTakeoff = 14,
    kMinoKiteCtrlFly = 15,
    kMinoKiteCtrlSurfing = 16,
    kMinoKiteCtrlLanding = 17,
};

// KiteMinoWork::scriptRequest: the ScriptCtrlDef status minoKiteFrameBody sets (relocation names).
enum MinoKiteCtrlRequest : std::int32_t {
    kMinoKiteRequestJump = 8,
    kMinoKiteRequestFlapWing = 9,
    kMinoKiteRequestFly = 10,
    kMinoKiteRequestGlide = 11,
    kMinoKiteRequestStop = 12,
};

// The minotaur kite work (kind 0): _SCRMallocAlign(ptn, 0x350, 0x10) in nico_SmallKiteMinoStart.
struct KiteMinoWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    AnimalWork animal;
    AnimalOptimize optimize;
    std::int32_t playerObj;
    std::int32_t bossObj;     // guess
    std::int32_t partnerObj;  // guess
    std::int32_t isLeader;    // guess
    std::int32_t hasBoss;     // guess
    Ptr32<KiteMinoEditWorkInitData> editWorkInitData;
    std::uint8_t pad38[0x8];
    SmallAnimalAIParam playerAIParam;
    std::uint8_t padA0[0x60];
    SmallAnimalAIParam bossAIParam;     // guess
    SmallAnimalAIParam partnerAIParam;  // guess
    SmallAnimalAIParam aiParam1C0;
    Ptr32<SmallAnimalAIParam> targetAIParam;  // guess
    std::uint8_t pad224[0xC];
    float forwardAxis[4];  // guess
    float forwardFlat[4];  // guess
    std::int32_t controlMode;
    std::int32_t prevControlMode;
    std::int32_t prevState;         // guess
    std::int32_t state;             // guess
    std::int32_t prevRequestState;  // guess
    std::int32_t requestState;      // guess
    std::int32_t stateAccepted;     // guess
    std::int32_t scriptRequest;     // guess
    float stateDuration;            // guess
    float pitchRerollTimer;         // guess
    std::int32_t unused_278;        // only zeroed
    float speedRerollTimer;         // guess
    float stateTime;                // guess
    float pitchRerollElapsed;       // guess
    float unused_modeElapsed;       // written, never read; guess
    float speedRerollElapsed;       // guess
    float bossDeathTime;            // guess
    std::uint8_t pad294[0xC];
    float quat[4];             // guess
    float invQuat[4];          // guess
    float partnerAvoidTurn;    // guess
    float motionSpeedRatio;    // guess
    float targetSpeedRatio;    // guess
    float forwardSpeedRatio;   // guess
    float targetForwardRatio;  // guess
    float wingAngle;           // guess
    float partnerAvoidScale;   // guess
    float verticalAccel;       // guess
    float forwardAccel;        // guess
    std::uint8_t pad2E4[0xC];
    float localVelocity[4];       // guess
    float partnerAvoidOffset[4];  // guess
    float turn;                   // guess
    float targetTurn;             // guess
    float pitch;                  // guess
    float targetPitch;            // guess
    std::int32_t deathPointSel;   // guess
    std::uint8_t pad324[0xC];
    float basicVelocity[4];    // guess
    float targetForwardSpeed;  // guess
    std::uint8_t pad344[0xC];
};
static_assert(offsetof(KiteMinoWork, animal) == 0x0);
static_assert(offsetof(KiteMinoWork, optimize) == 0x14);
static_assert(offsetof(KiteMinoWork, playerObj) == 0x20);
static_assert(offsetof(KiteMinoWork, bossObj) == 0x24);
static_assert(offsetof(KiteMinoWork, partnerObj) == 0x28);
static_assert(offsetof(KiteMinoWork, isLeader) == 0x2C);
static_assert(offsetof(KiteMinoWork, hasBoss) == 0x30);
static_assert(offsetof(KiteMinoWork, editWorkInitData) == 0x34);
static_assert(offsetof(KiteMinoWork, playerAIParam) == 0x40);
static_assert(offsetof(KiteMinoWork, playerAIParam.pos) == 0x40);
static_assert(offsetof(KiteMinoWork, playerAIParam.quat) == 0x50);
static_assert(offsetof(KiteMinoWork, playerAIParam.dir) == 0x60);
static_assert(offsetof(KiteMinoWork, playerAIParam.dirXZ) == 0x70);
static_assert(offsetof(KiteMinoWork, playerAIParam.dist) == 0x80);
static_assert(offsetof(KiteMinoWork, playerAIParam.distXZ) == 0x84);
static_assert(offsetof(KiteMinoWork, playerAIParam.dY) == 0x88);
static_assert(offsetof(KiteMinoWork, playerAIParam.dirDot) == 0x8C);
static_assert(offsetof(KiteMinoWork, playerAIParam.dirXZDot) == 0x90);
static_assert(offsetof(KiteMinoWork, bossAIParam) == 0x100);
static_assert(offsetof(KiteMinoWork, bossAIParam.pos) == 0x100);
static_assert(offsetof(KiteMinoWork, bossAIParam.quat) == 0x110);
static_assert(offsetof(KiteMinoWork, bossAIParam.dir) == 0x120);
static_assert(offsetof(KiteMinoWork, bossAIParam.dirXZ) == 0x130);
static_assert(offsetof(KiteMinoWork, bossAIParam.dist) == 0x140);
static_assert(offsetof(KiteMinoWork, bossAIParam.distXZ) == 0x144);
static_assert(offsetof(KiteMinoWork, bossAIParam.dY) == 0x148);
static_assert(offsetof(KiteMinoWork, bossAIParam.dirDot) == 0x14C);
static_assert(offsetof(KiteMinoWork, bossAIParam.dirXZDot) == 0x150);
static_assert(offsetof(KiteMinoWork, partnerAIParam) == 0x160);
static_assert(offsetof(KiteMinoWork, partnerAIParam.pos) == 0x160);
static_assert(offsetof(KiteMinoWork, partnerAIParam.quat) == 0x170);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dir) == 0x180);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dirXZ) == 0x190);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dist) == 0x1A0);
static_assert(offsetof(KiteMinoWork, partnerAIParam.distXZ) == 0x1A4);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dY) == 0x1A8);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dirDot) == 0x1AC);
static_assert(offsetof(KiteMinoWork, partnerAIParam.dirXZDot) == 0x1B0);
static_assert(offsetof(KiteMinoWork, aiParam1C0) == 0x1C0);
static_assert(offsetof(KiteMinoWork, aiParam1C0.pos) == 0x1C0);
static_assert(offsetof(KiteMinoWork, aiParam1C0.quat) == 0x1D0);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dir) == 0x1E0);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dirXZ) == 0x1F0);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dist) == 0x200);
static_assert(offsetof(KiteMinoWork, aiParam1C0.distXZ) == 0x204);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dY) == 0x208);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dirDot) == 0x20C);
static_assert(offsetof(KiteMinoWork, aiParam1C0.dirXZDot) == 0x210);
static_assert(offsetof(KiteMinoWork, targetAIParam) == 0x220);
static_assert(offsetof(KiteMinoWork, forwardAxis) == 0x230);
static_assert(offsetof(KiteMinoWork, forwardFlat) == 0x240);
static_assert(offsetof(KiteMinoWork, controlMode) == 0x250);
static_assert(offsetof(KiteMinoWork, prevControlMode) == 0x254);
static_assert(offsetof(KiteMinoWork, prevState) == 0x258);
static_assert(offsetof(KiteMinoWork, state) == 0x25C);
static_assert(offsetof(KiteMinoWork, prevRequestState) == 0x260);
static_assert(offsetof(KiteMinoWork, requestState) == 0x264);
static_assert(offsetof(KiteMinoWork, stateAccepted) == 0x268);
static_assert(offsetof(KiteMinoWork, scriptRequest) == 0x26C);
static_assert(offsetof(KiteMinoWork, stateDuration) == 0x270);
static_assert(offsetof(KiteMinoWork, pitchRerollTimer) == 0x274);
static_assert(offsetof(KiteMinoWork, unused_278) == 0x278);
static_assert(offsetof(KiteMinoWork, speedRerollTimer) == 0x27C);
static_assert(offsetof(KiteMinoWork, stateTime) == 0x280);
static_assert(offsetof(KiteMinoWork, pitchRerollElapsed) == 0x284);
static_assert(offsetof(KiteMinoWork, unused_modeElapsed) == 0x288);
static_assert(offsetof(KiteMinoWork, speedRerollElapsed) == 0x28C);
static_assert(offsetof(KiteMinoWork, bossDeathTime) == 0x290);
static_assert(offsetof(KiteMinoWork, quat) == 0x2A0);
static_assert(offsetof(KiteMinoWork, invQuat) == 0x2B0);
static_assert(offsetof(KiteMinoWork, partnerAvoidTurn) == 0x2C0);
static_assert(offsetof(KiteMinoWork, motionSpeedRatio) == 0x2C4);
static_assert(offsetof(KiteMinoWork, targetSpeedRatio) == 0x2C8);
static_assert(offsetof(KiteMinoWork, forwardSpeedRatio) == 0x2CC);
static_assert(offsetof(KiteMinoWork, targetForwardRatio) == 0x2D0);
static_assert(offsetof(KiteMinoWork, wingAngle) == 0x2D4);
static_assert(offsetof(KiteMinoWork, partnerAvoidScale) == 0x2D8);
static_assert(offsetof(KiteMinoWork, verticalAccel) == 0x2DC);
static_assert(offsetof(KiteMinoWork, forwardAccel) == 0x2E0);
static_assert(offsetof(KiteMinoWork, localVelocity) == 0x2F0);
static_assert(offsetof(KiteMinoWork, partnerAvoidOffset) == 0x300);
static_assert(offsetof(KiteMinoWork, turn) == 0x310);
static_assert(offsetof(KiteMinoWork, targetTurn) == 0x314);
static_assert(offsetof(KiteMinoWork, pitch) == 0x318);
static_assert(offsetof(KiteMinoWork, targetPitch) == 0x31C);
static_assert(offsetof(KiteMinoWork, deathPointSel) == 0x320);
static_assert(offsetof(KiteMinoWork, basicVelocity) == 0x330);
static_assert(offsetof(KiteMinoWork, targetForwardSpeed) == 0x340);
static_assert(sizeof(KiteMinoWork) == 0x350);

// AI_InitSurpriseArrow / AI_SetSurprisedArea / AI_CheckNearArrow.
struct AnimalSurpriseArrow {
    std::int32_t unused_00;  // only zeroed
    float surprisedArea;
};
static_assert(offsetof(AnimalSurpriseArrow, unused_00) == 0x00);
static_assert(offsetof(AnimalSurpriseArrow, surprisedArea) == 0x04);
static_assert(sizeof(AnimalSurpriseArrow) == 0x8);

// AI_InitGexCommonWork, reached through AnimalWork.word10 (AI_SetAnimalWorkParam).
struct GexCommonWork {
    std::int32_t tailCut;       // GexCutTail sets it; the tail detaches  // guess
    std::int32_t tailShot;      // 1 when the attached tail takes an arrow; the gex falls (states 23/24)  // guess
    std::int32_t unused_dead;   // written, never read; guess
    std::int32_t tailDetached;  // set as the tail drops; states 23/24 wait for it  // guess
};
static_assert(offsetof(GexCommonWork, tailCut) == 0x00);
static_assert(offsetof(GexCommonWork, tailShot) == 0x04);
static_assert(offsetof(GexCommonWork, unused_dead) == 0x08);
static_assert(offsetof(GexCommonWork, tailDetached) == 0x0C);
static_assert(sizeof(GexCommonWork) == 0x10);

enum GexState : std::int32_t {    // guess
    kGexStateIdle = 1,            // guess
    kGexStateTurn = 2,            // guess
    kGexStateDash = 4,            // guess
    kGexStatePlayerOn = 10,       // the player stands on it; Jump once it leaves; guess
    kGexStateJump = 11,           // guess
    kGexStateReturn = 14,         // left the bounds: walks back (GoF / Back); guess
    kGexStateReturnTurn = 15,     // turns in place until it faces inward; guess
    kGexStateFlee = 16,           // engaged outside the bounds; guess
    kGexStateOnSurface = 17,      // on a 0xC000 collision attribute; guess
    kGexStateOutOfBounds = 18,    // more than 20 s outside the bounds; guess
    kGexStateOnAttrGround = 19,   // more than 20 s on the attribute ground; guess
    kGexStateWanderOut = 20,      // walks outside the bounds; guess
    kGexStateBackAway = 21,       // a target offset behind it: backs away; guess
    kGexStateBackStop = 22,       // stops turned, then Turn; guess
    kGexStateTailShot = 23,       // tail shot on ground of 45 degrees or less (TailDamage)
    kGexStateTailShotSlope = 24,  // tail shot on a steeper slope (ReFall / TailFallDamage)
    kGexStateStartled = 25,       // guess
    kGexStateShot = 26,           // guess
    kGexStateDeath = 28,          // guess
    kGexStateSink = 29,           // guess
    kGexStateHidden = 30,         // guess
};

enum GexMotion : std::int32_t {     // guess
    kGexMotionDash = 40,            // guess
    kGexMotionGoF = 41,             // guess
    kGexMotionBack = 42,            // guess
    kGexMotionStop = 43,            // guess
    kGexMotionStopL = 44,           // guess
    kGexMotionStopR = 45,           // guess
    kGexMotionReFall = 48,          // guess
    kGexMotionAccel = 49,           // guess
    kGexMotionDeath = 50,           // guess
    kGexMotionDeathFall = 51,       // guess
    kGexMotionJump = 52,            // guess
    kGexMotionShock = 53,           // guess
    kGexMotionTailDamage = 54,      // guess
    kGexMotionTailFallDamage = 55,  // guess
};

// GexWork::turn: 6 and 7 are the turns that set ScriptCtrlDef_SCRGoL / SCRGoR (updateSmallAnimalTurnState); 5 clears
// turnInput; 8 and 9 are set only by the Return state, with the Back and GoF motions.
enum GexTurn : std::int32_t {
    kGexTurnNone = 5,
    kGexTurnL = 6,
    kGexTurnR = 7,
    kGexTurnBack = 8,     // guess
    kGexTurnForward = 9,  // guess
};

// The gex work (kind 7 kame, kind 2 lizard): _SCRMallocAlign(ptn, 0x210, 0x10) in nico_SmallKameStart and nico_SmallLizardStart.
struct GexWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    AnimalWork animal;
    AnimalOptimize optimize;
    AnimalLayout layout;
    std::uint8_t pad38[0x8];
    Ptr32<void> editWorkInitData;
    std::int32_t playerObj;
    std::uint8_t pad48[0x4];
    std::int32_t unused_4C;  // only zeroed
    SmallAnimalAIParam playerAIParam;
    SmallAnimalAIParam aiParamB0;
    float lastClearPos[4];     // guess
    std::int32_t wasInBounds;  // guess
    float stateDuration;       // guess
    float stateTime;           // guess
    float turnRerollPeriod;    // guess
    float turnRerollTimer;     // guess
    float onAttrGroundTime;    // guess
    float outOfBoundsTime;     // guess
    float prevPlayerDist;      // guess
    float playerSpeed;         // guess
    float prevPlayerSpeed;     // guess
    float playerAccel;         // guess
    std::uint8_t pad14C[0x4];
    float playerPrevPos[4];     // guess
    float forwardAxis[4];       // guess
    float forwardFlat[4];       // guess
    float invQuat[4];           // guess
    std::int32_t prevState;     // guess
    std::int32_t state;         // guess
    std::int32_t prevTurn;      // guess
    std::int32_t turn;          // guess
    std::int32_t motion;        // guess
    float speedRate;            // guess
    float rootScaleRatio;       // guess
    std::int32_t deathStarted;  // guess
    float sinkStartY;           // guess
    AnimalSurpriseArrow surpriseArrow;
    std::int32_t impactKills;  // guess
    GexCommonWork gexCommon;
    float stateTimeRate;                  // guess
    std::int32_t targetOffsetOn;          // guess
    std::int32_t fallbackTargetOffsetOn;  // retail stores zero only  // guess
    float unused_1DC;                     // written, never read
    float targetOffset[4];                // guess
    float fallbackTargetOffset[4];        // guess
    float motionSpeedRatio;               // guess
    float turnInput;                      // guess
    std::int32_t unused_208;              // written, never read
    Ptr32<void> setupRecord;              // guess
};
static_assert(offsetof(GexWork, animal) == 0x0);
static_assert(offsetof(GexWork, optimize) == 0x14);
static_assert(offsetof(GexWork, layout) == 0x20);
static_assert(offsetof(GexWork, layout.pos) == 0x20);
static_assert(offsetof(GexWork, layout.radius) == 0x30);
static_assert(offsetof(GexWork, layout.halfHeight) == 0x34);
static_assert(offsetof(GexWork, editWorkInitData) == 0x40);
static_assert(offsetof(GexWork, playerObj) == 0x44);
static_assert(offsetof(GexWork, unused_4C) == 0x4C);
static_assert(offsetof(GexWork, playerAIParam) == 0x50);
static_assert(offsetof(GexWork, playerAIParam.pos) == 0x50);
static_assert(offsetof(GexWork, playerAIParam.quat) == 0x60);
static_assert(offsetof(GexWork, playerAIParam.dir) == 0x70);
static_assert(offsetof(GexWork, playerAIParam.dirXZ) == 0x80);
static_assert(offsetof(GexWork, playerAIParam.dist) == 0x90);
static_assert(offsetof(GexWork, playerAIParam.distXZ) == 0x94);
static_assert(offsetof(GexWork, playerAIParam.dY) == 0x98);
static_assert(offsetof(GexWork, playerAIParam.dirDot) == 0x9C);
static_assert(offsetof(GexWork, playerAIParam.dirXZDot) == 0xA0);
static_assert(offsetof(GexWork, aiParamB0) == 0xB0);
static_assert(offsetof(GexWork, aiParamB0.pos) == 0xB0);
static_assert(offsetof(GexWork, aiParamB0.quat) == 0xC0);
static_assert(offsetof(GexWork, aiParamB0.dir) == 0xD0);
static_assert(offsetof(GexWork, aiParamB0.dirXZ) == 0xE0);
static_assert(offsetof(GexWork, aiParamB0.dist) == 0xF0);
static_assert(offsetof(GexWork, aiParamB0.distXZ) == 0xF4);
static_assert(offsetof(GexWork, aiParamB0.dY) == 0xF8);
static_assert(offsetof(GexWork, aiParamB0.dirDot) == 0xFC);
static_assert(offsetof(GexWork, aiParamB0.dirXZDot) == 0x100);
static_assert(offsetof(GexWork, lastClearPos) == 0x110);
static_assert(offsetof(GexWork, wasInBounds) == 0x120);
static_assert(offsetof(GexWork, stateDuration) == 0x124);
static_assert(offsetof(GexWork, stateTime) == 0x128);
static_assert(offsetof(GexWork, turnRerollPeriod) == 0x12C);
static_assert(offsetof(GexWork, turnRerollTimer) == 0x130);
static_assert(offsetof(GexWork, onAttrGroundTime) == 0x134);
static_assert(offsetof(GexWork, outOfBoundsTime) == 0x138);
static_assert(offsetof(GexWork, prevPlayerDist) == 0x13C);
static_assert(offsetof(GexWork, playerSpeed) == 0x140);
static_assert(offsetof(GexWork, prevPlayerSpeed) == 0x144);
static_assert(offsetof(GexWork, playerAccel) == 0x148);
static_assert(offsetof(GexWork, playerPrevPos) == 0x150);
static_assert(offsetof(GexWork, forwardAxis) == 0x160);
static_assert(offsetof(GexWork, forwardFlat) == 0x170);
static_assert(offsetof(GexWork, invQuat) == 0x180);
static_assert(offsetof(GexWork, prevState) == 0x190);
static_assert(offsetof(GexWork, state) == 0x194);
static_assert(offsetof(GexWork, prevTurn) == 0x198);
static_assert(offsetof(GexWork, turn) == 0x19C);
static_assert(offsetof(GexWork, motion) == 0x1A0);
static_assert(offsetof(GexWork, speedRate) == 0x1A4);
static_assert(offsetof(GexWork, rootScaleRatio) == 0x1A8);
static_assert(offsetof(GexWork, deathStarted) == 0x1AC);
static_assert(offsetof(GexWork, sinkStartY) == 0x1B0);
static_assert(offsetof(GexWork, surpriseArrow) == 0x1B4);
static_assert(offsetof(GexWork, surpriseArrow.unused_00) == 0x1B4);
static_assert(offsetof(GexWork, surpriseArrow.surprisedArea) == 0x1B8);
static_assert(offsetof(GexWork, impactKills) == 0x1BC);
static_assert(offsetof(GexWork, gexCommon) == 0x1C0);
static_assert(offsetof(GexWork, gexCommon.tailCut) == 0x1C0);
static_assert(offsetof(GexWork, gexCommon.tailShot) == 0x1C4);
static_assert(offsetof(GexWork, gexCommon.unused_dead) == 0x1C8);
static_assert(offsetof(GexWork, gexCommon.tailDetached) == 0x1CC);
static_assert(offsetof(GexWork, stateTimeRate) == 0x1D0);
static_assert(offsetof(GexWork, targetOffsetOn) == 0x1D4);
static_assert(offsetof(GexWork, fallbackTargetOffsetOn) == 0x1D8);
static_assert(offsetof(GexWork, unused_1DC) == 0x1DC);
static_assert(offsetof(GexWork, targetOffset) == 0x1E0);
static_assert(offsetof(GexWork, fallbackTargetOffset) == 0x1F0);
static_assert(offsetof(GexWork, motionSpeedRatio) == 0x200);
static_assert(offsetof(GexWork, turnInput) == 0x204);
static_assert(offsetof(GexWork, unused_208) == 0x208);
static_assert(offsetof(GexWork, setupRecord) == 0x20C);
static_assert(sizeof(GexWork) == 0x210);

}  // namespace gamecore
