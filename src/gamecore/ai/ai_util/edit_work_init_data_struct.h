#pragma once

#include <cstddef>
#include <cstdint>

// The block getEditWorkInitData returns for an object, read per class. One struct per owner: the fields
// are the offsets its readers use, typed by the width they read. No size: the binary only hands back a
// pointer.
namespace gamecore {

struct NamazuEditWorkInitData {
    std::uint8_t pad00[0x8];
    float waterSurfOfs;
    std::int32_t heightControlFlag;
    float swimMaxTurn;
    float swimBasicVelocity;
    float swimMotRatioMin;
    float swimMotRatioMax;
    float swimMotRatioAccel;
    float swimMotRatioAccelScale;
    float swimMotRatioBreakScale;
    float swimMotRatioTurnScale;
    float swimMotRatioResisScale;
    float swimAccelAc;
    float swimAccelMax;
    float swimSideAccelAc;
    float swimSideAccelMax;
    float swimTurnAccel;
    float swimAccelTime;
    float swimOrientTime;
    float swimYawRatio;
    float planeRotAngleMax;
    float planeRotAngleMin;
    float planeRotAngleVelocity;
    float upDownTimeMax;
    float upDownTimeMin;
    float turnMotRatio;
    float turnMotRatioAccel;
    float rot180xDistRatio;
    float rot180xVelScale;
    float rot90xTimeRatio;
    float rot90xDistRatio;
    float rot90xVelScale;
    float rot90zTimeRatio;
    float rot90zDistRatio;
    float rot90zVelScale;
    float rot90zVelBase;
    float slowAccelMax;
    float slowAccelAc;
    float slowMotRatioAccel;
    float slowMotRatioTrg;
    float restOrientTimeBreak;
    float restOrientTimeBase;
    float restOrientTimeRand;
    float actTimeBase;
    float actTimeRand;
    float parentMotAddRatio;
    float parentVelScale;
    float parentAccelScale;
};
static_assert(offsetof(NamazuEditWorkInitData, waterSurfOfs) == 0x8);
static_assert(offsetof(NamazuEditWorkInitData, heightControlFlag) == 0xC);
static_assert(offsetof(NamazuEditWorkInitData, swimMaxTurn) == 0x10);
static_assert(offsetof(NamazuEditWorkInitData, swimBasicVelocity) == 0x14);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioMin) == 0x18);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioMax) == 0x1C);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioAccel) == 0x20);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioAccelScale) == 0x24);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioBreakScale) == 0x28);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioTurnScale) == 0x2C);
static_assert(offsetof(NamazuEditWorkInitData, swimMotRatioResisScale) == 0x30);
static_assert(offsetof(NamazuEditWorkInitData, swimAccelAc) == 0x34);
static_assert(offsetof(NamazuEditWorkInitData, swimAccelMax) == 0x38);
static_assert(offsetof(NamazuEditWorkInitData, swimSideAccelAc) == 0x3C);
static_assert(offsetof(NamazuEditWorkInitData, swimSideAccelMax) == 0x40);
static_assert(offsetof(NamazuEditWorkInitData, swimTurnAccel) == 0x44);
static_assert(offsetof(NamazuEditWorkInitData, swimAccelTime) == 0x48);
static_assert(offsetof(NamazuEditWorkInitData, swimOrientTime) == 0x4C);
static_assert(offsetof(NamazuEditWorkInitData, swimYawRatio) == 0x50);
static_assert(offsetof(NamazuEditWorkInitData, planeRotAngleMax) == 0x54);
static_assert(offsetof(NamazuEditWorkInitData, planeRotAngleMin) == 0x58);
static_assert(offsetof(NamazuEditWorkInitData, planeRotAngleVelocity) == 0x5C);
static_assert(offsetof(NamazuEditWorkInitData, upDownTimeMax) == 0x60);
static_assert(offsetof(NamazuEditWorkInitData, upDownTimeMin) == 0x64);
static_assert(offsetof(NamazuEditWorkInitData, turnMotRatio) == 0x68);
static_assert(offsetof(NamazuEditWorkInitData, turnMotRatioAccel) == 0x6C);
static_assert(offsetof(NamazuEditWorkInitData, rot180xDistRatio) == 0x70);
static_assert(offsetof(NamazuEditWorkInitData, rot180xVelScale) == 0x74);
static_assert(offsetof(NamazuEditWorkInitData, rot90xTimeRatio) == 0x78);
static_assert(offsetof(NamazuEditWorkInitData, rot90xDistRatio) == 0x7C);
static_assert(offsetof(NamazuEditWorkInitData, rot90xVelScale) == 0x80);
static_assert(offsetof(NamazuEditWorkInitData, rot90zTimeRatio) == 0x84);
static_assert(offsetof(NamazuEditWorkInitData, rot90zDistRatio) == 0x88);
static_assert(offsetof(NamazuEditWorkInitData, rot90zVelScale) == 0x8C);
static_assert(offsetof(NamazuEditWorkInitData, rot90zVelBase) == 0x90);
static_assert(offsetof(NamazuEditWorkInitData, slowAccelMax) == 0x94);
static_assert(offsetof(NamazuEditWorkInitData, slowAccelAc) == 0x98);
static_assert(offsetof(NamazuEditWorkInitData, slowMotRatioAccel) == 0x9C);
static_assert(offsetof(NamazuEditWorkInitData, slowMotRatioTrg) == 0xA0);
static_assert(offsetof(NamazuEditWorkInitData, restOrientTimeBreak) == 0xA4);
static_assert(offsetof(NamazuEditWorkInitData, restOrientTimeBase) == 0xA8);
static_assert(offsetof(NamazuEditWorkInitData, restOrientTimeRand) == 0xAC);
static_assert(offsetof(NamazuEditWorkInitData, actTimeBase) == 0xB0);
static_assert(offsetof(NamazuEditWorkInitData, actTimeRand) == 0xB4);
static_assert(offsetof(NamazuEditWorkInitData, parentMotAddRatio) == 0xB8);
static_assert(offsetof(NamazuEditWorkInitData, parentVelScale) == 0xBC);
static_assert(offsetof(NamazuEditWorkInitData, parentAccelScale) == 0xC0);

struct KiteMinoEditWorkInitData {
    float targetHeightOfs;    // guess
    float targetHeightRange;  // guess
    float partnerAvoidDist;   // guess
    float baseForwardSpeed;   // guess
    float turnSpeed;          // guess
    float speedRerollTime;    // guess
    std::uint8_t pad18[0x4];
    float leaderSpeedRatio;              // guess
    float speedRatioMin;                 // guess
    float speedRatioMax;                 // guess
    float forwardRatioMin;               // guess
    float forwardRatioMax;               // guess
    float simplifiedForwardRatio;        // guess
    float minoKiteForwardRatio;          // guess
    float wingAngleMin;                  // guess
    float wingAngleMax;                  // guess
    float partnerAvoidScaleMin;          // guess
    float partnerAvoidScaleMid;          // guess
    float partnerAvoidScaleMax;          // guess
    float speedRatioRate;                // guess
    float forwardAccelRate;              // guess
    float forwardAccelTarget;            // guess
    float simplifiedForwardAccelRate;    // guess
    float simplifiedForwardAccelTarget;  // guess
    float minoKiteForwardAccelRate;      // guess
    float minoKiteForwardAccelTarget;    // guess
};
static_assert(offsetof(KiteMinoEditWorkInitData, targetHeightOfs) == 0x0);
static_assert(offsetof(KiteMinoEditWorkInitData, targetHeightRange) == 0x4);
static_assert(offsetof(KiteMinoEditWorkInitData, partnerAvoidDist) == 0x8);
static_assert(offsetof(KiteMinoEditWorkInitData, baseForwardSpeed) == 0xC);
static_assert(offsetof(KiteMinoEditWorkInitData, turnSpeed) == 0x10);
static_assert(offsetof(KiteMinoEditWorkInitData, speedRerollTime) == 0x14);
static_assert(offsetof(KiteMinoEditWorkInitData, leaderSpeedRatio) == 0x1C);
static_assert(offsetof(KiteMinoEditWorkInitData, speedRatioMin) == 0x20);
static_assert(offsetof(KiteMinoEditWorkInitData, speedRatioMax) == 0x24);
static_assert(offsetof(KiteMinoEditWorkInitData, forwardRatioMin) == 0x28);
static_assert(offsetof(KiteMinoEditWorkInitData, forwardRatioMax) == 0x2C);
static_assert(offsetof(KiteMinoEditWorkInitData, simplifiedForwardRatio) == 0x30);
static_assert(offsetof(KiteMinoEditWorkInitData, minoKiteForwardRatio) == 0x34);
static_assert(offsetof(KiteMinoEditWorkInitData, wingAngleMin) == 0x38);
static_assert(offsetof(KiteMinoEditWorkInitData, wingAngleMax) == 0x3C);
static_assert(offsetof(KiteMinoEditWorkInitData, partnerAvoidScaleMin) == 0x40);
static_assert(offsetof(KiteMinoEditWorkInitData, partnerAvoidScaleMid) == 0x44);
static_assert(offsetof(KiteMinoEditWorkInitData, partnerAvoidScaleMax) == 0x48);
static_assert(offsetof(KiteMinoEditWorkInitData, speedRatioRate) == 0x4C);
static_assert(offsetof(KiteMinoEditWorkInitData, forwardAccelRate) == 0x50);
static_assert(offsetof(KiteMinoEditWorkInitData, forwardAccelTarget) == 0x54);
static_assert(offsetof(KiteMinoEditWorkInitData, simplifiedForwardAccelRate) == 0x58);
static_assert(offsetof(KiteMinoEditWorkInitData, simplifiedForwardAccelTarget) == 0x5C);
static_assert(offsetof(KiteMinoEditWorkInitData, minoKiteForwardAccelRate) == 0x60);
static_assert(offsetof(KiteMinoEditWorkInitData, minoKiteForwardAccelTarget) == 0x64);

struct PlayerEditWorkInitData {
    std::uint8_t pad00[0x34];
    float playerDiveHeightMax;
    float playerDiveHeightMin;
    std::uint8_t pad3C[0x8];
    float playerInputCntTime;
    float playerFaintTime;
    float horseChkLength;
    float horseChkMidLength;
    std::uint8_t pad54[0x4];
    float hpRegenRate;   // processCharacterActionDamage: HP added per second once hpRegenDelay has passed  // guess
    float hpRegenDelay;  // seconds after the last damage before HP comes back  // guess
    std::uint8_t pad60[0x10];
    float playerTorchExtinguished;
    std::uint8_t pad74[0x4];
    float yawInputBorder;
    float pitchInputBorder;
    float ofstYawRange;
    float ofstYawInitVel;
    float ofstYawAccel;
    float ofstYawDecAngle;
    float ofstYawDecRatioPow;
    float ofstYawNormMaxVel;
    float ofstYawDecMaxVel;
    float baseYawInitVel;
    float baseYawAccel;
    float baseYawBrake;
    float baseYawMaxVel;
    float baseYawLimitDecAngle;
    float baseYawLimitDecRatioPow;
    float ofstPitchRange;
    float ofstPitchInitVel;
    float ofstPitchAccel;
    float ofstPitchDecAngle;
    float ofstPitchDecRatioPow;
    float ofstPitchNormMaxVel;
    float ofstPitchDecMaxVel;
    float basePitchInitVel;
    float basePitchAccel;
    float basePitchBrake;
    float basePitchMaxVel;
    float basePitchLimitDecAngle;
    float basePitchLimitDecRatioPow;
};
static_assert(offsetof(PlayerEditWorkInitData, playerDiveHeightMax) == 0x34);
static_assert(offsetof(PlayerEditWorkInitData, playerDiveHeightMin) == 0x38);
static_assert(offsetof(PlayerEditWorkInitData, playerInputCntTime) == 0x44);
static_assert(offsetof(PlayerEditWorkInitData, playerFaintTime) == 0x48);
static_assert(offsetof(PlayerEditWorkInitData, horseChkLength) == 0x4C);
static_assert(offsetof(PlayerEditWorkInitData, horseChkMidLength) == 0x50);
static_assert(offsetof(PlayerEditWorkInitData, hpRegenRate) == 0x58);
static_assert(offsetof(PlayerEditWorkInitData, hpRegenDelay) == 0x5C);
static_assert(offsetof(PlayerEditWorkInitData, playerTorchExtinguished) == 0x70);
static_assert(offsetof(PlayerEditWorkInitData, yawInputBorder) == 0x78);
static_assert(offsetof(PlayerEditWorkInitData, pitchInputBorder) == 0x7C);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawRange) == 0x80);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawInitVel) == 0x84);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawAccel) == 0x88);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawDecAngle) == 0x8C);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawDecRatioPow) == 0x90);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawNormMaxVel) == 0x94);
static_assert(offsetof(PlayerEditWorkInitData, ofstYawDecMaxVel) == 0x98);
static_assert(offsetof(PlayerEditWorkInitData, baseYawInitVel) == 0x9C);
static_assert(offsetof(PlayerEditWorkInitData, baseYawAccel) == 0xA0);
static_assert(offsetof(PlayerEditWorkInitData, baseYawBrake) == 0xA4);
static_assert(offsetof(PlayerEditWorkInitData, baseYawMaxVel) == 0xA8);
static_assert(offsetof(PlayerEditWorkInitData, baseYawLimitDecAngle) == 0xAC);
static_assert(offsetof(PlayerEditWorkInitData, baseYawLimitDecRatioPow) == 0xB0);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchRange) == 0xB4);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchInitVel) == 0xB8);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchAccel) == 0xBC);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchDecAngle) == 0xC0);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchDecRatioPow) == 0xC4);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchNormMaxVel) == 0xC8);
static_assert(offsetof(PlayerEditWorkInitData, ofstPitchDecMaxVel) == 0xCC);
static_assert(offsetof(PlayerEditWorkInitData, basePitchInitVel) == 0xD0);
static_assert(offsetof(PlayerEditWorkInitData, basePitchAccel) == 0xD4);
static_assert(offsetof(PlayerEditWorkInitData, basePitchBrake) == 0xD8);
static_assert(offsetof(PlayerEditWorkInitData, basePitchMaxVel) == 0xDC);
static_assert(offsetof(PlayerEditWorkInitData, basePitchLimitDecAngle) == 0xE0);
static_assert(offsetof(PlayerEditWorkInitData, basePitchLimitDecRatioPow) == 0xE4);

// The block horse->editData holds; the arrays are the wall-angle bands charaAIActionDecision selects by offset.
struct HorseEditWorkInitData {
    float sidePlay;
    float addAttainAngle;
    float rayWidth;
    float alongWallAngle;          // guess
    float steerInterpRate;         // guess
    float padNeutralSlowDownTime;  // guess
    float runStopColiParam[4];     // guess
    float runNStopColiParam[4];    // guess
    float walkStopColiParam[4];    // guess
    float forceStopLength;
    float cliffRunStopColiParam[4];   // guess
    float cliffRunNStopColiParam[4];  // guess
    float cliffWalkStopColiParam[4];  // guess
    float cliffForceStopLength;
    float lowMotionSpeed;
    float midMotionSpeed;
    float highMotionSpeed;
    float stopColiLength;
    float dashTurnColiLength;
    float dashTurnColiAngle;
    float wallTurnDeg;
    float cancelWalkLength;
    float cancelWalkDeg;
    float acceleMeasureTime;
    float runNrmSpeedRatio;
    float runMaxSpeedTime;
};
static_assert(offsetof(HorseEditWorkInitData, addAttainAngle) == 0x4);
static_assert(offsetof(HorseEditWorkInitData, rayWidth) == 0x8);
static_assert(offsetof(HorseEditWorkInitData, padNeutralSlowDownTime) == 0x14);
static_assert(offsetof(HorseEditWorkInitData, runStopColiParam) == 0x18);
static_assert(offsetof(HorseEditWorkInitData, runNStopColiParam) == 0x28);
static_assert(offsetof(HorseEditWorkInitData, walkStopColiParam) == 0x38);
static_assert(offsetof(HorseEditWorkInitData, forceStopLength) == 0x48);
static_assert(offsetof(HorseEditWorkInitData, cliffRunStopColiParam) == 0x4C);
static_assert(offsetof(HorseEditWorkInitData, cliffRunNStopColiParam) == 0x5C);
static_assert(offsetof(HorseEditWorkInitData, cliffWalkStopColiParam) == 0x6C);
static_assert(offsetof(HorseEditWorkInitData, cliffForceStopLength) == 0x7C);
static_assert(offsetof(HorseEditWorkInitData, lowMotionSpeed) == 0x80);
static_assert(offsetof(HorseEditWorkInitData, dashTurnColiAngle) == 0x94);
static_assert(offsetof(HorseEditWorkInitData, wallTurnDeg) == 0x98);
static_assert(offsetof(HorseEditWorkInitData, cancelWalkLength) == 0x9C);
static_assert(offsetof(HorseEditWorkInitData, runMaxSpeedTime) == 0xAC);

struct BatEditWorkInitData {
    float flyVelocity;
    float flySubPointRadius;
    float flySubPointDist;
    float flySubPointTime;
    float flyAccel;
    float groupArea;
    float flyEventTimeBase;
    float flyEventTimeRand;
    float flyEventSphereRadius;
    float flyEventPointTimeRand;
    float waitEventDist;
    float attackEventDist;
    float attackEventEndDist;
    std::uint8_t pad34[0x4];
    float restEventTimeBase;
    float restEventTimeRand;
    std::uint8_t pad40[0x8];
    float pathCheckRadius;
    float pathCheckHeight;
};
static_assert(offsetof(BatEditWorkInitData, flyVelocity) == 0x0);
static_assert(offsetof(BatEditWorkInitData, flySubPointRadius) == 0x4);
static_assert(offsetof(BatEditWorkInitData, flySubPointDist) == 0x8);
static_assert(offsetof(BatEditWorkInitData, flySubPointTime) == 0xC);
static_assert(offsetof(BatEditWorkInitData, flyAccel) == 0x10);
static_assert(offsetof(BatEditWorkInitData, groupArea) == 0x14);
static_assert(offsetof(BatEditWorkInitData, flyEventTimeBase) == 0x18);
static_assert(offsetof(BatEditWorkInitData, flyEventTimeRand) == 0x1C);
static_assert(offsetof(BatEditWorkInitData, flyEventSphereRadius) == 0x20);
static_assert(offsetof(BatEditWorkInitData, flyEventPointTimeRand) == 0x24);
static_assert(offsetof(BatEditWorkInitData, waitEventDist) == 0x28);
static_assert(offsetof(BatEditWorkInitData, attackEventDist) == 0x2C);
static_assert(offsetof(BatEditWorkInitData, attackEventEndDist) == 0x30);
static_assert(offsetof(BatEditWorkInitData, restEventTimeBase) == 0x38);
static_assert(offsetof(BatEditWorkInitData, restEventTimeRand) == 0x3C);
static_assert(offsetof(BatEditWorkInitData, pathCheckRadius) == 0x48);
static_assert(offsetof(BatEditWorkInitData, pathCheckHeight) == 0x4C);

struct KiteEditWorkInitData {
    std::uint8_t pad00[0x4];
    float flyHeightRange;  // guess
    float exitHeight;      // driveEntityJudgeState5Exit's goal-height exit threshold  // guess
    float lineAreaLev;
    float lineAreaVer;
    float groupArea;
    float motRatioRandRange;
    float mass;
    float air;
    float gravityRatio;
    float baseVelocity;
    std::uint8_t pad2C[0x4];
    float takeoffForce[4];
    float flyForce[4];
    float diveForce[4];
    float surfForce[4];
    float landForce[4];
    float flyYThetaOfs;
    float flyPitchScale;
    float flyMotPitchScale;
    float flyGroupForceMax;
    float diveYThetaOfs;
    float divePitchScale;
    float diveMotPitchScale;
    float diveGroupForceMax;
    float circleGroupForceMax;
    float flyTurnTime180;
    float flyTurnTime0;
    float noPathTurnTime180;
    float noPathTurnTime0;
    float landTurnTime180;
    float rollVel;
    std::uint8_t padBC[0x4];
    float takeoffVel0[4];
    float playerSlowDist;
    float playerRunDist;
    float playerFastDist;
    float landMotTimeScale;
    float landPitchOfsScale;
    float pathCheckHeight;
    float pathCheckRadius;
    float pParentAddMotRatio;
    float pParentForceScale;
    float pParentPathHeight;
    float pParentColCheckLength;
    float pParentLineAreaVer;
    float pParentFlyYThetaOfs;
    float pParentDiveYThetaOfs;
    std::int32_t pParentSurfEnable;  // guess
    float sinkAccel;                 // guess
    float sinkSpeed;                 // guess
    float landArea;
    float passArea;
    float restTimeBase;
    float restTimeRand;
    float circleTimeBase;
    float circleTimeRand;
    float circleRadius;
    float circleRRange;
};
static_assert(offsetof(KiteEditWorkInitData, flyHeightRange) == 0x4);
static_assert(offsetof(KiteEditWorkInitData, exitHeight) == 0x8);
static_assert(offsetof(KiteEditWorkInitData, lineAreaLev) == 0xC);
static_assert(offsetof(KiteEditWorkInitData, lineAreaVer) == 0x10);
static_assert(offsetof(KiteEditWorkInitData, groupArea) == 0x14);
static_assert(offsetof(KiteEditWorkInitData, motRatioRandRange) == 0x18);
static_assert(offsetof(KiteEditWorkInitData, mass) == 0x1C);
static_assert(offsetof(KiteEditWorkInitData, air) == 0x20);
static_assert(offsetof(KiteEditWorkInitData, gravityRatio) == 0x24);
static_assert(offsetof(KiteEditWorkInitData, baseVelocity) == 0x28);
static_assert(offsetof(KiteEditWorkInitData, takeoffForce) == 0x30);
static_assert(offsetof(KiteEditWorkInitData, flyForce) == 0x40);
static_assert(offsetof(KiteEditWorkInitData, diveForce) == 0x50);
static_assert(offsetof(KiteEditWorkInitData, landForce) == 0x70);
static_assert(offsetof(KiteEditWorkInitData, flyMotPitchScale) == 0x88);
static_assert(offsetof(KiteEditWorkInitData, flyYThetaOfs) == 0x80);
static_assert(offsetof(KiteEditWorkInitData, flyPitchScale) == 0x84);
static_assert(offsetof(KiteEditWorkInitData, flyGroupForceMax) == 0x8C);
static_assert(offsetof(KiteEditWorkInitData, diveYThetaOfs) == 0x90);
static_assert(offsetof(KiteEditWorkInitData, divePitchScale) == 0x94);
static_assert(offsetof(KiteEditWorkInitData, diveMotPitchScale) == 0x98);
static_assert(offsetof(KiteEditWorkInitData, diveGroupForceMax) == 0x9C);
static_assert(offsetof(KiteEditWorkInitData, flyTurnTime180) == 0xA4);
static_assert(offsetof(KiteEditWorkInitData, flyTurnTime0) == 0xA8);
static_assert(offsetof(KiteEditWorkInitData, landTurnTime180) == 0xB4);
static_assert(offsetof(KiteEditWorkInitData, rollVel) == 0xB8);
static_assert(offsetof(KiteEditWorkInitData, takeoffVel0) == 0xC0);
static_assert(offsetof(KiteEditWorkInitData, playerSlowDist) == 0xD0);
static_assert(offsetof(KiteEditWorkInitData, playerRunDist) == 0xD4);
static_assert(offsetof(KiteEditWorkInitData, playerFastDist) == 0xD8);
static_assert(offsetof(KiteEditWorkInitData, landMotTimeScale) == 0xDC);
static_assert(offsetof(KiteEditWorkInitData, landPitchOfsScale) == 0xE0);
static_assert(offsetof(KiteEditWorkInitData, pathCheckHeight) == 0xE4);
static_assert(offsetof(KiteEditWorkInitData, pathCheckRadius) == 0xE8);
static_assert(offsetof(KiteEditWorkInitData, pParentAddMotRatio) == 0xEC);
static_assert(offsetof(KiteEditWorkInitData, pParentForceScale) == 0xF0);
static_assert(offsetof(KiteEditWorkInitData, pParentPathHeight) == 0xF4);
static_assert(offsetof(KiteEditWorkInitData, pParentColCheckLength) == 0xF8);
static_assert(offsetof(KiteEditWorkInitData, pParentLineAreaVer) == 0xFC);
static_assert(offsetof(KiteEditWorkInitData, pParentFlyYThetaOfs) == 0x100);
static_assert(offsetof(KiteEditWorkInitData, pParentDiveYThetaOfs) == 0x104);
static_assert(offsetof(KiteEditWorkInitData, pParentSurfEnable) == 0x108);
static_assert(offsetof(KiteEditWorkInitData, sinkAccel) == 0x10C);
static_assert(offsetof(KiteEditWorkInitData, sinkSpeed) == 0x110);
static_assert(offsetof(KiteEditWorkInitData, landArea) == 0x114);
static_assert(offsetof(KiteEditWorkInitData, passArea) == 0x118);
static_assert(offsetof(KiteEditWorkInitData, restTimeBase) == 0x11C);
static_assert(offsetof(KiteEditWorkInitData, restTimeRand) == 0x120);
static_assert(offsetof(KiteEditWorkInitData, circleTimeBase) == 0x124);
static_assert(offsetof(KiteEditWorkInitData, circleTimeRand) == 0x128);
static_assert(offsetof(KiteEditWorkInitData, circleRadius) == 0x12C);
static_assert(offsetof(KiteEditWorkInitData, circleRRange) == 0x130);
static_assert(offsetof(KiteEditWorkInitData, surfForce) == 0x60);
static_assert(offsetof(KiteEditWorkInitData, circleGroupForceMax) == 0xA0);
static_assert(offsetof(KiteEditWorkInitData, noPathTurnTime180) == 0xAC);
static_assert(offsetof(KiteEditWorkInitData, noPathTurnTime0) == 0xB0);
static_assert(sizeof(KiteEditWorkInitData) == 0x134);

// buddhaUniqParam (retail-only, no preview names): SCRFuncBuddhaMissileMain's fire window.
struct BuddhaEditWorkInitData {
    float missileRangeMin;  // guess
    float missileRangeMax;  // guess
    float missileWaitNear;  // guess
    float missileWaitFar;   // guess
};
static_assert(offsetof(BuddhaEditWorkInitData, missileRangeMin) == 0x0);
static_assert(offsetof(BuddhaEditWorkInitData, missileRangeMax) == 0x4);
static_assert(offsetof(BuddhaEditWorkInitData, missileWaitNear) == 0x8);
static_assert(offsetof(BuddhaEditWorkInitData, missileWaitFar) == 0xC);

}  // namespace gamecore
