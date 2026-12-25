#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// The row of the scr_data_manager sheet (_SCRDataManager) initScriptDataSystem builds a script character's
// SCRDataCtrlWork from. The return* refs replace their plain twins when the character restarts from its return flag.
struct SCRDataManager {
    std::uint32_t ctrlType;                               // guess
    ::kernel::ps2mem::BackRef<void> pathParamRef;         // guess
    ::kernel::ps2mem::BackRef<void> perceptionRef;        // guess
    ::kernel::ps2mem::BackRef<void> startModeRef;         // guess
    ::kernel::ps2mem::BackRef<void> returnModeRef;        // guess
    ::kernel::ps2mem::BackRef<void> returnCtrlStatusRef;  // guess
    ::kernel::ps2mem::BackRef<void> deathModeRef;         // guess
    ::kernel::ps2mem::BackRef<void> deathStartMotionRef;  // guess
    ::kernel::ps2mem::BackRef<void> motionListRef;        // guess
    ::kernel::ps2mem::BackRef<void> deadMotionListRef;    // guess
    ::kernel::ps2mem::BackRef<void> stageListRef;         // guess
    ::kernel::ps2mem::BackRef<void> startFuncListRef;     // guess
    ::kernel::ps2mem::BackRef<void> baseFuncListRef;      // guess
    ::kernel::ps2mem::BackRef<void> frameFuncListRef;     // guess
    ::kernel::ps2mem::BackRef<void> angryRef;             // createAngryWork  // guess
    ::kernel::ps2mem::BackRef<void> eyeModeRef;        // guess
    ::kernel::ps2mem::BackRef<void> returnEyeModeRef;  // guess
    ::kernel::ps2mem::BackRef<void> bossBgmScriptRef;  // SCRDataCtrlWork::bossBgmScript  // guess
    ::kernel::ps2mem::BackRef<void> hintRef;           // createHintWork  // guess
    ::kernel::ps2mem::BackRef<void> deathLoopMotionRef;  // SCRDataCtrlWork::deathLoopMotion  // guess
    ::kernel::ps2mem::BackRef<void> arrowNodeRef;        // createArrowThrustWork  // guess
};
static_assert(offsetof(SCRDataManager, ctrlType) == 0x0);
static_assert(offsetof(SCRDataManager, pathParamRef) == 0x4);
static_assert(offsetof(SCRDataManager, perceptionRef) == 0x8);
static_assert(offsetof(SCRDataManager, startModeRef) == 0xC);
static_assert(offsetof(SCRDataManager, returnModeRef) == 0x10);
static_assert(offsetof(SCRDataManager, returnCtrlStatusRef) == 0x14);
static_assert(offsetof(SCRDataManager, deathModeRef) == 0x18);
static_assert(offsetof(SCRDataManager, deathStartMotionRef) == 0x1C);
static_assert(offsetof(SCRDataManager, motionListRef) == 0x20);
static_assert(offsetof(SCRDataManager, deadMotionListRef) == 0x24);
static_assert(offsetof(SCRDataManager, stageListRef) == 0x28);
static_assert(offsetof(SCRDataManager, startFuncListRef) == 0x2C);
static_assert(offsetof(SCRDataManager, baseFuncListRef) == 0x30);
static_assert(offsetof(SCRDataManager, frameFuncListRef) == 0x34);
static_assert(offsetof(SCRDataManager, angryRef) == 0x38);
static_assert(offsetof(SCRDataManager, eyeModeRef) == 0x3C);
static_assert(offsetof(SCRDataManager, returnEyeModeRef) == 0x40);
static_assert(offsetof(SCRDataManager, bossBgmScriptRef) == 0x44);
static_assert(offsetof(SCRDataManager, hintRef) == 0x48);
static_assert(offsetof(SCRDataManager, deathLoopMotionRef) == 0x4C);
static_assert(offsetof(SCRDataManager, arrowNodeRef) == 0x50);
static_assert(sizeof(SCRDataManager) == 0x54);

// A row of the scr_initpath_status sheet (_SCRInitPathStatus), SCRDataManager::pathParamRef: the path work settings
// initScriptDataSystem hands to createUserPathWorkEx and the path setters. The two angles are degrees.
struct SCRInitPathStatus {
    float passageRange;             // guess
    float attainRange;              // guess
    float searchRouteMaxAngle;      // guess
    float routeMinAngle;            // guess
    float pathRayWideDist;          // guess
    float pathRayWide;              // guess
    std::uint32_t rayByRealCol;     // guess
    float searchRadius;             // guess
    std::uint32_t passageWideRay;   // guess
    std::uint32_t stabilizeY;       // guess
    std::uint32_t angleStabilizeY;  // guess
    std::uint32_t pathGroupIndex;   // guess
};
static_assert(offsetof(SCRInitPathStatus, passageRange) == 0x0);
static_assert(offsetof(SCRInitPathStatus, attainRange) == 0x4);
static_assert(offsetof(SCRInitPathStatus, searchRouteMaxAngle) == 0x8);
static_assert(offsetof(SCRInitPathStatus, routeMinAngle) == 0xC);
static_assert(offsetof(SCRInitPathStatus, pathRayWideDist) == 0x10);
static_assert(offsetof(SCRInitPathStatus, pathRayWide) == 0x14);
static_assert(offsetof(SCRInitPathStatus, rayByRealCol) == 0x18);
static_assert(offsetof(SCRInitPathStatus, searchRadius) == 0x1C);
static_assert(offsetof(SCRInitPathStatus, passageWideRay) == 0x20);
static_assert(offsetof(SCRInitPathStatus, stabilizeY) == 0x24);
static_assert(offsetof(SCRInitPathStatus, angleStabilizeY) == 0x28);
static_assert(offsetof(SCRInitPathStatus, pathGroupIndex) == 0x2C);
static_assert(sizeof(SCRInitPathStatus) == 0x30);

}  // namespace gamecore
