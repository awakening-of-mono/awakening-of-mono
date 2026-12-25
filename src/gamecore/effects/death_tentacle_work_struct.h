#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// The death tentacle: CreateDeathTentacle allocates the 0x60 work, its thread spawns the 0x390 nodes.
namespace gamecore {

struct DeathTentacleNodeWork;

// iosMallocAlign(ptn, 0x60, 0x10) in CreateDeathTentacle.
struct DeathTentacleWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float originPos[4];             // guess
    std::int32_t ownerObj;          // guess
    std::int32_t pointCount;        // guess
    std::int32_t nodeCount;         // guess
    std::int32_t ribbonNodeCount;   // guess
    std::int32_t damagePointCount;  // guess
    std::int32_t damagePoints;      // guess
    std::uint8_t pad28[0x8];
    float interestPos[4];              // guess
    std::int32_t maxNodeCount;         // guess
    Ptr32<float> pointFade;            // guess
    Ptr32<void> ribbonPathTable;       // guess
    std::int32_t meshNodePriorityAdd;  // guess
    std::int32_t segmentMeshCount;     // guess
    Ptr32<DeathTentacleNodeWork> headNode;
    std::int32_t chainReady;  // guess
    std::uint8_t pad5C[0x4];
};
static_assert(offsetof(DeathTentacleWork, originPos) == 0x0);
static_assert(offsetof(DeathTentacleWork, ownerObj) == 0x10);
static_assert(offsetof(DeathTentacleWork, pointCount) == 0x14);
static_assert(offsetof(DeathTentacleWork, nodeCount) == 0x18);
static_assert(offsetof(DeathTentacleWork, ribbonNodeCount) == 0x1C);
static_assert(offsetof(DeathTentacleWork, damagePointCount) == 0x20);
static_assert(offsetof(DeathTentacleWork, damagePoints) == 0x24);
static_assert(offsetof(DeathTentacleWork, interestPos) == 0x30);
static_assert(offsetof(DeathTentacleWork, maxNodeCount) == 0x40);
static_assert(offsetof(DeathTentacleWork, pointFade) == 0x44);
static_assert(offsetof(DeathTentacleWork, ribbonPathTable) == 0x48);
static_assert(offsetof(DeathTentacleWork, meshNodePriorityAdd) == 0x4C);
static_assert(offsetof(DeathTentacleWork, segmentMeshCount) == 0x50);
static_assert(offsetof(DeathTentacleWork, headNode) == 0x54);
static_assert(offsetof(DeathTentacleWork, chainReady) == 0x58);
static_assert(sizeof(DeathTentacleWork) == 0x60);

// physicsAnimInterpolate takes it at node +0x1B0 and +0x260; AI_GetAccelA3XYZ, B, C, AI_GetPosition3XYZ and AI_GetVelocity3XYZ write the named vectors.
struct DeathTentacleCurve {
    float accelA[4];
    float accelB[4];
    float accelC[4];
    float startVel[4];    // guess
    float startAccel[4];  // guess
    float startPos[4];    // guess
    float endPos[4];      // guess
    float endVel[4];      // guess
    float position[4];
    float velocity[4];
    float curveTime;    // guess
    float elapsedTime;  // guess
    std::uint8_t padA8[0x8];
};
static_assert(offsetof(DeathTentacleCurve, accelA) == 0x0);
static_assert(offsetof(DeathTentacleCurve, accelB) == 0x10);
static_assert(offsetof(DeathTentacleCurve, accelC) == 0x20);
static_assert(offsetof(DeathTentacleCurve, startVel) == 0x30);
static_assert(offsetof(DeathTentacleCurve, startAccel) == 0x40);
static_assert(offsetof(DeathTentacleCurve, startPos) == 0x50);
static_assert(offsetof(DeathTentacleCurve, endPos) == 0x60);
static_assert(offsetof(DeathTentacleCurve, endVel) == 0x70);
static_assert(offsetof(DeathTentacleCurve, position) == 0x80);
static_assert(offsetof(DeathTentacleCurve, velocity) == 0x90);
static_assert(offsetof(DeathTentacleCurve, curveTime) == 0xA0);
static_assert(offsetof(DeathTentacleCurve, elapsedTime) == 0xA4);
static_assert(sizeof(DeathTentacleCurve) == 0xB0);

// The span aiAccelWorkInit clears, at node +0x100.
struct DeathTentacleMotion {
    DeathTentacleCurve curve00;
    DeathTentacleCurve curveB0;
    DeathTentacleCurve curve160;
    float originPos[4];          // guess
    float targetPos[4];          // guess
    float targetVel[4];          // guess
    std::int32_t curPointIndex;  // guess
    float targetDist;            // guess
};
static_assert(offsetof(DeathTentacleMotion, curve00) == 0x0);
static_assert(offsetof(DeathTentacleMotion, curveB0) == 0xB0);
static_assert(offsetof(DeathTentacleMotion, curve160) == 0x160);
static_assert(offsetof(DeathTentacleMotion, originPos) == 0x210);
static_assert(offsetof(DeathTentacleMotion, targetPos) == 0x220);
static_assert(offsetof(DeathTentacleMotion, targetVel) == 0x230);
static_assert(offsetof(DeathTentacleMotion, curPointIndex) == 0x240);
static_assert(offsetof(DeathTentacleMotion, targetDist) == 0x244);
static_assert(sizeof(DeathTentacleMotion) == 0x248);

// DeathTentacleNodeWork::state, stepped by updateAiStateMachine; aiStateTransitionInit and
// aiCameraTargetingTick switch on state - 1. 10 is left once every node of the owner has finished.
enum DeathTentacleState : std::int32_t {
    kDeathTentacleExtend = 1,        // points laid along baseDir from basePos, 5 s; guess
    kDeathTentacleRise = 2,          // 5 s; guess
    kDeathTentacleSway = 3,          // 5 s at time scale 3; guess
    kDeathTentacleReach = 4,         // toward the player's position, timed from the distance; guess
    kDeathTentacleNearPlayer = 5,    // until the player is within 3 units; guess
    kDeathTentacleCurl = 6,          // guess
    kDeathTentacleToEnd = 7,         // until the curve reaches endPos; guess
    kDeathTentacleFollowPoints = 8,  // until curPointIndex reaches pointCount; guess
    kDeathTentacleFinish = 9,        // waits for every node of the owner; guess
    kDeathTentacleDone = 10,         // guess
};

// iosMallocAlign(objPtn, 0x390, 0x10) in runDeathTentacleChain, one per spawned script object.
struct DeathTentacleNodeWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t allocPtn;  // guess
    Ptr32<DeathTentacleWork> owner;
    std::int32_t playerObj;
    std::int32_t unused_modelId;    // written, never read; guess
    std::int32_t drawMode;          // guess
    std::int32_t segmentMeshes[8];  // guess
    std::int32_t ribbonPathTable;   // guess
    std::int32_t state;             // guess
    std::int32_t prevState;         // guess
    float unused_totalTime;         // written, never read; guess
    float stateDuration;            // guess
    float stateTime;                // guess
    std::int32_t finished;          // guess
    float prevPlayerPos[4];         // guess
    float playerVelocity[4];        // guess
    Ptr32<void> points;             // guess
    Ptr32<void> prevPoints;         // guess
    std::uint8_t pad78[0x4];
    float segmentLength;             // guess
    std::int32_t unused_80;          // written, never read
    std::int32_t pointCount;         // guess
    std::int32_t advanceStartPoint;  // guess
    std::int32_t emergingFromBase;   // guess
    std::int32_t startPointIndex;    // guess
    float startPointPos;             // guess
    std::int32_t endPointIndex;      // guess
    float endPointPos;               // guess
    float orientQuat[4];             // guess
    float basePos[4];                // guess
    float baseDir[4];                // guess
    float originPos[4];              // guess
    float targetPos[4];              // guess
    float randomDir[4];              // guess
    DeathTentacleMotion motion;
    std::uint8_t pad348[0x8];
    float stateTimeScale;   // guess
    float prevTimeScale;    // guess
    float moveSpeed;        // guess
    float wiggleAccel;      // guess
    float wiggleAmplitude;  // guess
    std::uint8_t pad364[0xC];
    float interestPos[4];  // guess
    Ptr32<DeathTentacleNodeWork> nextNode;
    std::int32_t interestCount;  // guess
    std::uint8_t pad388[0x8];
};
static_assert(offsetof(DeathTentacleNodeWork, allocPtn) == 0x0);
static_assert(offsetof(DeathTentacleNodeWork, owner) == 0x4);
static_assert(offsetof(DeathTentacleNodeWork, playerObj) == 0x8);
static_assert(offsetof(DeathTentacleNodeWork, unused_modelId) == 0xC);
static_assert(offsetof(DeathTentacleNodeWork, drawMode) == 0x10);
static_assert(offsetof(DeathTentacleNodeWork, segmentMeshes) == 0x14);
static_assert(offsetof(DeathTentacleNodeWork, ribbonPathTable) == 0x34);
static_assert(offsetof(DeathTentacleNodeWork, state) == 0x38);
static_assert(offsetof(DeathTentacleNodeWork, prevState) == 0x3C);
static_assert(offsetof(DeathTentacleNodeWork, unused_totalTime) == 0x40);
static_assert(offsetof(DeathTentacleNodeWork, stateDuration) == 0x44);
static_assert(offsetof(DeathTentacleNodeWork, stateTime) == 0x48);
static_assert(offsetof(DeathTentacleNodeWork, finished) == 0x4C);
static_assert(offsetof(DeathTentacleNodeWork, prevPlayerPos) == 0x50);
static_assert(offsetof(DeathTentacleNodeWork, playerVelocity) == 0x60);
static_assert(offsetof(DeathTentacleNodeWork, points) == 0x70);
static_assert(offsetof(DeathTentacleNodeWork, prevPoints) == 0x74);
static_assert(offsetof(DeathTentacleNodeWork, segmentLength) == 0x7C);
static_assert(offsetof(DeathTentacleNodeWork, unused_80) == 0x80);
static_assert(offsetof(DeathTentacleNodeWork, pointCount) == 0x84);
static_assert(offsetof(DeathTentacleNodeWork, advanceStartPoint) == 0x88);
static_assert(offsetof(DeathTentacleNodeWork, emergingFromBase) == 0x8C);
static_assert(offsetof(DeathTentacleNodeWork, startPointIndex) == 0x90);
static_assert(offsetof(DeathTentacleNodeWork, startPointPos) == 0x94);
static_assert(offsetof(DeathTentacleNodeWork, endPointIndex) == 0x98);
static_assert(offsetof(DeathTentacleNodeWork, endPointPos) == 0x9C);
static_assert(offsetof(DeathTentacleNodeWork, orientQuat) == 0xA0);
static_assert(offsetof(DeathTentacleNodeWork, basePos) == 0xB0);
static_assert(offsetof(DeathTentacleNodeWork, baseDir) == 0xC0);
static_assert(offsetof(DeathTentacleNodeWork, originPos) == 0xD0);
static_assert(offsetof(DeathTentacleNodeWork, targetPos) == 0xE0);
static_assert(offsetof(DeathTentacleNodeWork, randomDir) == 0xF0);
static_assert(offsetof(DeathTentacleNodeWork, motion) == 0x100);
static_assert(offsetof(DeathTentacleNodeWork, stateTimeScale) == 0x350);
static_assert(offsetof(DeathTentacleNodeWork, prevTimeScale) == 0x354);
static_assert(offsetof(DeathTentacleNodeWork, moveSpeed) == 0x358);
static_assert(offsetof(DeathTentacleNodeWork, wiggleAccel) == 0x35C);
static_assert(offsetof(DeathTentacleNodeWork, wiggleAmplitude) == 0x360);
static_assert(offsetof(DeathTentacleNodeWork, interestPos) == 0x370);
static_assert(offsetof(DeathTentacleNodeWork, nextNode) == 0x380);
static_assert(offsetof(DeathTentacleNodeWork, interestCount) == 0x384);
static_assert(sizeof(DeathTentacleNodeWork) == 0x390);

}  // namespace gamecore
