#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// The user path work (RETAIL). Size: nico_SmallKiteAdvertiseStart allocates 0x3C60 for one, and the guard
// works hold one at +0x10 with the human ctrl work at +0x3C70. The script control work holds the ex form
// at +0; its gaze ctrl work starts at +0x3CC0.
namespace gamecore {

// The two point lists of UserPathWork (execPointListSort): a count, then up to 896 (setSearchPointMax) entries.
struct UserPathPointEntry {
    std::int16_t pointIdx;  // guess
    std::int16_t areaType;  // guess
    float distSq;           // guess
};
static_assert(offsetof(UserPathPointEntry, pointIdx) == 0x0);
static_assert(offsetof(UserPathPointEntry, areaType) == 0x2);
static_assert(offsetof(UserPathPointEntry, distSq) == 0x4);
static_assert(sizeof(UserPathPointEntry) == 0x8);

struct UserPathPointList {
    std::int32_t count;  // guess
    UserPathPointEntry entries04[896];
};
static_assert(offsetof(UserPathPointList, count) == 0x0);
static_assert(offsetof(UserPathPointList, entries04) == 0x4);
static_assert(sizeof(UserPathPointList) == 0x1C04);

// The records getPointData, getLineData and getSubPointData return: 0x30 strides after a 0x10 header.
struct UserPathPointData {
    float pos[4];                    // guess
    std::uint32_t connectLineCount;  // the getConnectLineArray entry count  // guess
    std::int32_t connectLineOffset;  // getConnectLineArray returns the array plus it  // guess
    std::int32_t attrFlags;          // guess
    std::int16_t eventId;            // SCRConditionNextPointEventID  // guess
    std::uint16_t flags;             // guess
    std::int16_t connectAreaType;    // getConnectPointData's area type  // guess
    std::int16_t connectPointIdx;    // getConnectPointData's point  // guess
    std::uint8_t pad24[0xC];
};
static_assert(offsetof(UserPathPointData, pos) == 0x0);
static_assert(offsetof(UserPathPointData, connectLineCount) == 0x10);
static_assert(offsetof(UserPathPointData, connectLineOffset) == 0x14);
static_assert(offsetof(UserPathPointData, attrFlags) == 0x18);
static_assert(offsetof(UserPathPointData, eventId) == 0x1C);
static_assert(offsetof(UserPathPointData, flags) == 0x1E);
static_assert(offsetof(UserPathPointData, connectAreaType) == 0x20);
static_assert(offsetof(UserPathPointData, connectPointIdx) == 0x22);
static_assert(sizeof(UserPathPointData) == 0x30);

struct UserPathLineData {
    std::int16_t pointA;             // guess
    std::int16_t pointB;             // guess
    std::uint32_t defaultAttrFlags;  // allResetLineAttr restores attrFlags from it  // guess
    std::uint32_t attrFlags;         // guess
    std::uint16_t defaultPriority;   // allResetLineAttr restores priority from it  // guess
    std::uint16_t priority;          // guess
    std::int16_t eventLineIdA;       // guess
    std::int16_t eventLineIdB;       // guess
    float width;                     // guess
    float cost;                      // updatePathNodeWeights' weightDelta  // guess
    std::uint8_t pad1C[0x14];
};
static_assert(offsetof(UserPathLineData, pointA) == 0x0);
static_assert(offsetof(UserPathLineData, pointB) == 0x2);
static_assert(offsetof(UserPathLineData, defaultAttrFlags) == 0x4);
static_assert(offsetof(UserPathLineData, attrFlags) == 0x8);
static_assert(offsetof(UserPathLineData, defaultPriority) == 0xC);
static_assert(offsetof(UserPathLineData, priority) == 0xE);
static_assert(offsetof(UserPathLineData, eventLineIdA) == 0x10);
static_assert(offsetof(UserPathLineData, eventLineIdB) == 0x12);
static_assert(offsetof(UserPathLineData, width) == 0x14);
static_assert(offsetof(UserPathLineData, cost) == 0x18);
static_assert(sizeof(UserPathLineData) == 0x30);

// UserPathLineData::attrFlags. The route pick needs kPathLineRoute (unless forceRouteAttr) and skips a line set
// kPathLineClosed, as do the attain and retail walkers. setEventLineDir writes the direction field: dir 0 sets 0x10,
// dir 1 sets 0x20 (the pick will not take the line from pointB), dir 2 sets 0x40 (nor from pointA).
inline constexpr std::uint32_t kPathLineRoute = 0x2u;     // guess
inline constexpr std::uint32_t kPathLineClosed = 0x4u;    // guess
inline constexpr std::uint32_t kPathLineDirBoth = 0x10u;  // guess
inline constexpr std::uint32_t kPathLineDirAToB = 0x20u;  // guess
inline constexpr std::uint32_t kPathLineDirBToA = 0x40u;  // guess
inline constexpr std::uint32_t kPathLineDirMask = 0x70u;

struct UserPathSubPointData {
    float pos[4];                 // guess
    std::uint32_t flags;          // bit 1 marks a candidate for selectRandomChildSubPoint  // guess
    float attainDirAngleDeg;      // guess
    std::int16_t parentPointIdx;  // guess
    std::uint8_t pad1A[0x16];
};
static_assert(offsetof(UserPathSubPointData, pos) == 0x0);
static_assert(offsetof(UserPathSubPointData, flags) == 0x10);
static_assert(offsetof(UserPathSubPointData, attainDirAngleDeg) == 0x14);
static_assert(offsetof(UserPathSubPointData, parentPointIdx) == 0x18);
static_assert(sizeof(UserPathSubPointData) == 0x30);
// UserPathSubPointData::flags: findClosestWaypointByFlag and attainClosestChildSubPoint take only bit-0 sub-points as
// the closest to attain; selectRandomChildSubPoint and getConnectPPointIdx take only bit-1 ones.
inline constexpr std::uint32_t kPathSubPointClosestPick = 0x1u;  // guess
inline constexpr std::uint32_t kPathSubPointRandomPick = 0x2u;   // guess
// The records getRootPointData and getGoalPointData return: 0x30 strides after a 0x10 header.
struct UserPathRootPointData {             // guess
    float pos[4];                          // guess
    std::int32_t groupId;                  // getRootPointIdxForGroupID matches it  // guess
    std::uint32_t childGoalPointCount;     // getChildGoalPointIdxArray returns null when 0  // guess
    std::int32_t childGoalPointIdxOffset;  // getChildGoalPointIdxArray returns the data header plus it  // guess
    std::uint8_t pad1C[0x14];
};
static_assert(offsetof(UserPathRootPointData, pos) == 0x0);
static_assert(offsetof(UserPathRootPointData, groupId) == 0x10);
static_assert(offsetof(UserPathRootPointData, childGoalPointCount) == 0x14);
static_assert(offsetof(UserPathRootPointData, childGoalPointIdxOffset) == 0x18);
static_assert(sizeof(UserPathRootPointData) == 0x30);
struct UserPathGoalPointData {  // guess
    float pos[4];               // guess
    std::uint8_t pad10[0x4];
    std::uint32_t childSubPointCount;     // entries of getChildSubPointIdxArray  // guess
    std::int32_t childSubPointIdxOffset;  // getChildSubPointIdxArray returns the data header plus it  // guess
    std::uint8_t pad1C[0x14];
};
static_assert(offsetof(UserPathGoalPointData, pos) == 0x0);
static_assert(offsetof(UserPathGoalPointData, childSubPointCount) == 0x14);
static_assert(offsetof(UserPathGoalPointData, childSubPointIdxOffset) == 0x18);
static_assert(sizeof(UserPathGoalPointData) == 0x30);
// The record getDeadPointData returns: 0x30 strides after a 0x10 header.
struct UserPathDeadPointData {  // guess
    float pos[4];               // guess
    std::uint8_t pad10[0x8];
    std::int16_t deadType;  // getDeadPosAndQuaternion keeps only points whose type matches its t0  // guess
    std::uint8_t pad1A[0x16];
};
static_assert(offsetof(UserPathDeadPointData, pos) == 0x0);
static_assert(offsetof(UserPathDeadPointData, deadType) == 0x18);
static_assert(sizeof(UserPathDeadPointData) == 0x30);

// One record of the pathNodeTable cell (processUserPathWorkState steps them by 24).
struct PathNode {             // guess
    std::int16_t nodeIdx;     // guess
    std::int16_t pointIdx;    // guess
    std::int16_t areaIdx;     // guess
    std::int16_t parentNode;  // guess
    std::int16_t lineIdx;     // guess
    std::int16_t unsettled;   // guess
    float weight;             // guess
    std::uint32_t next;       // guess
    std::uint32_t prev;       // guess
};
static_assert(offsetof(PathNode, nodeIdx) == 0x0);
static_assert(offsetof(PathNode, pointIdx) == 0x2);
static_assert(offsetof(PathNode, areaIdx) == 0x4);
static_assert(offsetof(PathNode, parentNode) == 0x6);
static_assert(offsetof(PathNode, lineIdx) == 0x8);
static_assert(offsetof(PathNode, unsettled) == 0xA);
static_assert(offsetof(PathNode, weight) == 0xC);
static_assert(offsetof(PathNode, next) == 0x10);
static_assert(offsetof(PathNode, prev) == 0x14);
static_assert(sizeof(PathNode) == 0x18);

// One entry of UserPathWork::passages (getPassageWork: +0x100, stride 0x20, 20 entries).
struct PassageWork {
    float pos[4];           // guess
    std::int32_t routeEnd;  // guess
    std::int16_t pointIdx;  // guess
    std::int16_t lineIdx;   // guess
    std::int16_t lock;
    std::int16_t rayCut;
    std::int32_t areaIdx;  // guess
};
static_assert(offsetof(PassageWork, pos) == 0x0);
static_assert(offsetof(PassageWork, routeEnd) == 0x10);
static_assert(offsetof(PassageWork, pointIdx) == 0x14);
static_assert(offsetof(PassageWork, lineIdx) == 0x16);
static_assert(offsetof(PassageWork, lock) == 0x18);
static_assert(offsetof(PassageWork, rayCut) == 0x1A);
static_assert(offsetof(PassageWork, areaIdx) == 0x1C);
static_assert(sizeof(PassageWork) == 0x20);

enum UserPathMode : std::int32_t {  // guess
    kUserPathModeNone = -1,         // guess
    kUserPathModeAttain = 0,        // guess
    kUserPathModeRoute = 1,         // guess
};

// UserPathWorkEx::exMode (SCRFixStatus::userPathExMode); getPathExFinish groups 2..4 (sub point),
// 5..8 (goal point) and 9 (child sub point).
enum UserPathExMode : std::int32_t {
    kUserPathExNone = -1,             // createUserPathWorkEx's value; user path mode None
    kUserPathExAttain = 0,            // user path mode Attain; guess
    kUserPathExRoute = 1,             // user path mode Route; guess
    kUserPathExSubPointAngle = 2,     // sub point, with the goal direction only inside its attain angle; guess
    kUserPathExSubPointDir = 3,       // sub point, toward the goal; guess
    kUserPathExSubPointDirAngle = 4,  // sub point toward the goal, attain mode set inside the angle; guess
    kUserPathExGoalPos = 5,           // goal point, position only; guess
    kUserPathExGoalOwnerSide = 6,     // gpCalcDist from the goal on the owner's side, facing it, locked; guess
    kUserPathExGoalTargetSide = 7,    // gpCalcDist from the goal toward the target, every frame; guess
    kUserPathExGoalPosDir = 8,        // goal point with the sub point's direction; guess
    kUserPathExChildSubPoint = 9,     // random child sub points, counted in pPointPassageNum; guess
    kUserPathExTargetObj = 10,        // attains the target object; guess
};

// chkAttainExecOffsetData's result: where the target lies against UserPathWork::attainRange (distance band, height
// limit, angle limit). chkAttainExecColumn returns only the first two.
enum AttainExecResult : std::int32_t {
    kAttainExecOutside = 0,     // outside the angle limit, or inside it with the height out of range
    kAttainExecInside = 1,      // inside the distance band, the height limit and the angle limit
    kAttainExecTooFar = 2,      // inside the angle limit, beyond the band
    kAttainExecTooNear = 3,     // inside the angle limit, short of the band
    kAttainExecLevel = 4,       // |height| < the limit after the inside test failed: ordered floats never get here
    kAttainExecFacingAway = 5,  // inside the band and the height limit, outside the angle limit
};

struct UserPathWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float pos[4];  // resetUserPathWork: the owner's position
    float prevPos[4];
    float frontDir[4];            // guess
    float passageStartPos[4];     // guess
    std::int32_t attainSweepIdx;  // guess
    std::uint8_t pad44[0x0C];
    float tmpBasePos[4];
    float attainPos[4];
    float goalPos[4];
    std::int32_t routePointIdx;     // guess
    std::int32_t routeAreaIdx;      // guess
    std::int32_t entryPointIdx;     // guess
    std::int32_t entryAreaIdx;      // guess
    std::uint32_t attainUpdate;     // guess
    std::int32_t attainObj;         // guess
    std::uint8_t attainLink[0x08];  // a two-way link node into the attainment object's layout +0x118  // guess
    std::uint8_t padA0[0x04];
    std::int32_t attainLinked;  // guess
    std::int32_t attainDirOn;   // guess
    std::int32_t attainLock;
    float attainDir[4];      // guess
    float prevAttainDir[4];  // guess
    float attainOffset[4];   // guess
    std::int32_t attainMode;
    float attainRad;
    std::int32_t stabilizeY;
    std::int32_t angleStabilizeY;
    std::int32_t rayByRealCol;
    std::int32_t passageWideRay;
    std::uint8_t padF8[0x08];
    PassageWork passages[20];
    std::int32_t passageCount;
    std::int32_t execRayChk;
    std::int32_t prevExecRayChk;  // guess
    std::int32_t forceRouteAttr;
    std::int32_t routeColCheck;
    std::int32_t routeLock;
    std::int32_t playerWayColCheck;
    std::int32_t followMode;
    std::int32_t userPathMode;
    std::int32_t prevUserPathMode;  // guess
    std::int32_t stageArea;         // guess
    std::int32_t prevStageArea;     // guess
    float routeMinCos;              // guess
    float searchRouteMaxCos;        // guess
    float searchRadius;
    std::int32_t searchPointMax;
    float nearMinDist;
    std::int32_t selfCol;
    float reductionCos;
    float passageRange;     // guess
    float passageRangeMax;  // guess
    std::uint8_t pad3D4[0x0C];
    float attainRange[8];           // setAttainRangeStruct copies it as four doublewords
    std::int32_t directProbeDone;   // guess
    std::int32_t directProbeFound;  // guess
    std::int32_t wayFinish;
    std::int32_t wayForRoute;
    std::int32_t tempAttain;
    std::int32_t createTempAttain;
    std::int32_t routeSearchDone;  // guess
    std::int32_t nearPointIdx;     // guess
    std::int32_t nearAreaIdx;      // guess
    std::int32_t lastPassagePointIdx;
    std::int32_t lastPassageAreaIdx;
    std::int32_t nowPassagePointIdx;
    std::int32_t nowPassageAreaIdx;
    // Two point lists (execPointListSort): a count, then up to 896 (setSearchPointMax) 8-byte entries.
    std::int32_t pointListCount;
    std::uint8_t pointList[0x1C00];
    std::int32_t sortedListCount;     // guess
    std::uint8_t sortedList[0x1C00];  // guess
    float pathRayWideDist;            // guess
    std::int32_t pathRayWide;         // guess
    std::int32_t passageCallBack;
    std::int32_t passageCallBackParam;  // guess
    Ptr32<std::uint32_t> pathObjGroup;  // gcGlobalVar + 0x2EC + index * 4 // guess
    std::int32_t areaIdx;               // guess
    std::uint32_t realColJudgeFunc;
    std::uint8_t pad3C58[0x08];
};

static_assert(offsetof(UserPathWork, pos) == 0x0);
static_assert(offsetof(UserPathWork, prevPos) == 0x10);
static_assert(offsetof(UserPathWork, frontDir) == 0x20);
static_assert(offsetof(UserPathWork, passageStartPos) == 0x30);
static_assert(offsetof(UserPathWork, attainSweepIdx) == 0x40);
static_assert(offsetof(UserPathWork, pad44) == 0x44);
static_assert(offsetof(UserPathWork, tmpBasePos) == 0x50);
static_assert(offsetof(UserPathWork, attainPos) == 0x60);
static_assert(offsetof(UserPathWork, goalPos) == 0x70);
static_assert(offsetof(UserPathWork, routePointIdx) == 0x80);
static_assert(offsetof(UserPathWork, routeAreaIdx) == 0x84);
static_assert(offsetof(UserPathWork, entryPointIdx) == 0x88);
static_assert(offsetof(UserPathWork, entryAreaIdx) == 0x8C);
static_assert(offsetof(UserPathWork, attainUpdate) == 0x90);
static_assert(offsetof(UserPathWork, attainObj) == 0x94);
static_assert(offsetof(UserPathWork, attainLink) == 0x98);
static_assert(offsetof(UserPathWork, padA0) == 0xA0);
static_assert(offsetof(UserPathWork, attainLinked) == 0xA4);
static_assert(offsetof(UserPathWork, attainDirOn) == 0xA8);
static_assert(offsetof(UserPathWork, attainLock) == 0xAC);
static_assert(offsetof(UserPathWork, attainDir) == 0xB0);
static_assert(offsetof(UserPathWork, prevAttainDir) == 0xC0);
static_assert(offsetof(UserPathWork, attainOffset) == 0xD0);
static_assert(offsetof(UserPathWork, attainMode) == 0xE0);
static_assert(offsetof(UserPathWork, attainRad) == 0xE4);
static_assert(offsetof(UserPathWork, stabilizeY) == 0xE8);
static_assert(offsetof(UserPathWork, angleStabilizeY) == 0xEC);
static_assert(offsetof(UserPathWork, rayByRealCol) == 0xF0);
static_assert(offsetof(UserPathWork, passageWideRay) == 0xF4);
static_assert(offsetof(UserPathWork, padF8) == 0xF8);
static_assert(offsetof(UserPathWork, passages) == 0x100);
static_assert(offsetof(UserPathWork, passageCount) == 0x380);
static_assert(offsetof(UserPathWork, execRayChk) == 0x384);
static_assert(offsetof(UserPathWork, prevExecRayChk) == 0x388);
static_assert(offsetof(UserPathWork, forceRouteAttr) == 0x38C);
static_assert(offsetof(UserPathWork, routeColCheck) == 0x390);
static_assert(offsetof(UserPathWork, routeLock) == 0x394);
static_assert(offsetof(UserPathWork, playerWayColCheck) == 0x398);
static_assert(offsetof(UserPathWork, followMode) == 0x39C);
static_assert(offsetof(UserPathWork, userPathMode) == 0x3A0);
static_assert(offsetof(UserPathWork, prevUserPathMode) == 0x3A4);
static_assert(offsetof(UserPathWork, stageArea) == 0x3A8);
static_assert(offsetof(UserPathWork, prevStageArea) == 0x3AC);
static_assert(offsetof(UserPathWork, routeMinCos) == 0x3B0);
static_assert(offsetof(UserPathWork, searchRouteMaxCos) == 0x3B4);
static_assert(offsetof(UserPathWork, searchRadius) == 0x3B8);
static_assert(offsetof(UserPathWork, searchPointMax) == 0x3BC);
static_assert(offsetof(UserPathWork, nearMinDist) == 0x3C0);
static_assert(offsetof(UserPathWork, selfCol) == 0x3C4);
static_assert(offsetof(UserPathWork, reductionCos) == 0x3C8);
static_assert(offsetof(UserPathWork, passageRange) == 0x3CC);
static_assert(offsetof(UserPathWork, passageRangeMax) == 0x3D0);
static_assert(offsetof(UserPathWork, pad3D4) == 0x3D4);
static_assert(offsetof(UserPathWork, attainRange) == 0x3E0);
static_assert(offsetof(UserPathWork, directProbeDone) == 0x400);
static_assert(offsetof(UserPathWork, directProbeFound) == 0x404);
static_assert(offsetof(UserPathWork, wayFinish) == 0x408);
static_assert(offsetof(UserPathWork, wayForRoute) == 0x40C);
static_assert(offsetof(UserPathWork, tempAttain) == 0x410);
static_assert(offsetof(UserPathWork, createTempAttain) == 0x414);
static_assert(offsetof(UserPathWork, routeSearchDone) == 0x418);
static_assert(offsetof(UserPathWork, nearPointIdx) == 0x41C);
static_assert(offsetof(UserPathWork, nearAreaIdx) == 0x420);
static_assert(offsetof(UserPathWork, lastPassagePointIdx) == 0x424);
static_assert(offsetof(UserPathWork, lastPassageAreaIdx) == 0x428);
static_assert(offsetof(UserPathWork, nowPassagePointIdx) == 0x42C);
static_assert(offsetof(UserPathWork, nowPassageAreaIdx) == 0x430);
static_assert(offsetof(UserPathWork, pointListCount) == 0x434);
static_assert(offsetof(UserPathWork, pointList) == 0x438);
static_assert(offsetof(UserPathWork, sortedListCount) == 0x2038);
static_assert(offsetof(UserPathWork, sortedList) == 0x203C);
static_assert(offsetof(UserPathWork, pathRayWideDist) == 0x3C3C);
static_assert(offsetof(UserPathWork, pathRayWide) == 0x3C40);
static_assert(offsetof(UserPathWork, passageCallBack) == 0x3C44);
static_assert(offsetof(UserPathWork, passageCallBackParam) == 0x3C48);
static_assert(offsetof(UserPathWork, pathObjGroup) == 0x3C4C);
static_assert(offsetof(UserPathWork, areaIdx) == 0x3C50);
static_assert(offsetof(UserPathWork, realColJudgeFunc) == 0x3C54);
static_assert(offsetof(UserPathWork, pad3C58) == 0x3C58);
static_assert(sizeof(UserPathWork) == 0x3C60);

// The script control work's form: createUserPathWorkEx fills the tail, then runs createUserPathWork on +0.
struct UserPathWorkEx {
    UserPathWork path;
    std::int32_t exMode;
    std::int32_t prevExMode;       // guess
    std::uint32_t groupId[2];      // updateUserPathWorkEx compares the pair with one `ld`
    std::uint32_t prevGroupId[2];  // likewise  // guess
    std::int32_t gpSelectMode;
    std::int32_t forceInit;
    std::int32_t gpReference;
    float gpCalcDist;
    std::int32_t rootPointIdx;         // guess
    std::int32_t gpAreaType;           // guess
    std::int32_t gpIdx;                // guess
    std::int32_t gpRootPointIdx;       // guess
    std::int32_t subPointIdx;          // guess
    std::int32_t childSubPointIdx;     // guess
    std::int32_t exAttainMode;         // guess
    std::int32_t goalPointFinish;      // getPathExFinish 5..8  // guess
    std::int32_t subPointFinish;       // getPathExFinish 2..4  // guess
    std::int32_t childSubPointFinish;  // getPathExFinish 9  // guess
    std::int32_t pPointPassageNum;
    std::uint8_t pad3CB4[0x0C];
};

static_assert(offsetof(UserPathWorkEx, path) == 0x0);
static_assert(offsetof(UserPathWorkEx, exMode) == 0x3C60);
static_assert(offsetof(UserPathWorkEx, prevExMode) == 0x3C64);
static_assert(offsetof(UserPathWorkEx, groupId) == 0x3C68);
static_assert(offsetof(UserPathWorkEx, prevGroupId) == 0x3C70);
static_assert(offsetof(UserPathWorkEx, gpSelectMode) == 0x3C78);
static_assert(offsetof(UserPathWorkEx, forceInit) == 0x3C7C);
static_assert(offsetof(UserPathWorkEx, gpReference) == 0x3C80);
static_assert(offsetof(UserPathWorkEx, gpCalcDist) == 0x3C84);
static_assert(offsetof(UserPathWorkEx, rootPointIdx) == 0x3C88);
static_assert(offsetof(UserPathWorkEx, gpAreaType) == 0x3C8C);
static_assert(offsetof(UserPathWorkEx, gpIdx) == 0x3C90);
static_assert(offsetof(UserPathWorkEx, gpRootPointIdx) == 0x3C94);
static_assert(offsetof(UserPathWorkEx, subPointIdx) == 0x3C98);
static_assert(offsetof(UserPathWorkEx, childSubPointIdx) == 0x3C9C);
static_assert(offsetof(UserPathWorkEx, exAttainMode) == 0x3CA0);
static_assert(offsetof(UserPathWorkEx, goalPointFinish) == 0x3CA4);
static_assert(offsetof(UserPathWorkEx, subPointFinish) == 0x3CA8);
static_assert(offsetof(UserPathWorkEx, childSubPointFinish) == 0x3CAC);
static_assert(offsetof(UserPathWorkEx, pPointPassageNum) == 0x3CB0);
static_assert(offsetof(UserPathWorkEx, pad3CB4) == 0x3CB4);
static_assert(sizeof(UserPathWorkEx) == 0x3CC0);

}  // namespace gamecore
