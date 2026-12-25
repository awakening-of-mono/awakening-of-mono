#pragma once

#include "../ios/isys_accessors.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/isys/strhash_resolve.h"  // kernel::xff2sym — PS2 import fix-up model
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

extern void* getGoalPointDataByAreaIdx(void* obj, std::uint32_t idx, std::int32_t areaIdx);

inline std::int32_t getPointPosFromEvent(int pathInfo, std::int16_t eventId, void* outPos);

namespace gamecore {

// Forward declarations
extern void activeDemoCancel(int param);
// UNRECOVERABLE: the parameter's signedness -- preview GAMECORE 0x4010E270 only copies it
//   (`daddu t4,a0,zero` at 0x4010E284) and never sign- or zero-extends it.  CHOICE: `uint32_t`,
//   with the DEFINITION as tie-breaker; `int` and `unsigned int` are distinct types on MSVC, so
//   the old spelling named a second function that nothing defines.
// ⚠ `inline` HERE IS LOAD-BEARING, on this line and the four others in this file that carry it.
// Each names a definition that is itself `inline`, and a NON-inline redeclaration of an inline
// definition FORCES OUT-OF-LINE EMISSION in this TU, dragging in that body's whole callee graph.
// MEASURED 2026-09-05 both ways by a dumpbin diff over main.obj: `extern` took undefined
// externals from 845 to 875 (+30), `inline` gives +0.  It still closes the phantom -- the two
// sides become the SAME entity -- it just does not ask the compiler to emit anything.
inline void activeDemoStandby(uint32_t param);
extern void bossStatStartDemo();
extern SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptObj);
extern void forceSetPerceptionWork(void* selfObj, uint32_t* perceptionWords);
extern void setGpCalcDist(float gpCalcDist, int pathWorkRaw);  // f12, not a0 -- 0x401DD4B8 `swc1 f12,15444(a0)`
extern void setSearchRadius(float radius, int pathWork);
inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
extern void setAttainmentObj(intptr_t scrWork, intptr_t obj);
extern void setAttainmentObjAndOffset(intptr_t scrWork, intptr_t obj, const void* offset);
inline int getHitPosWayCollision(uint32_t collisionDb, uint8_t* outPos, uint8_t* startPos, float scaleFactor);
inline void setPerceptionParam(uint32_t* perceptionWork, uint32_t objectParam);
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
extern float getHorseInterpSpeed(void* obj);
extern std::int32_t execCondition(uint64_t obj, uint64_t conditionList);
extern void player_SetGripDamage(float damage, uint32_t objId);
extern void resetPassageWork(::gamecore::UserPathWork* scrWork);
inline void updateUserPathWorkEx(void* ownerObj, void* pathWork, int32_t param3);
inline int _sendProgramRotInput(uint8_t* scriptObj, uint8_t* dataPtr, uint8_t* inputVec, float param);
inline uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const uint32_t* strPtr);
inline void stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(const uint32_t* stageStrPtr,
                                                                     uint64_t targetObj);  // 0x401286B0
extern void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);
extern int32_t SCRSetCharaMotionPlaySpeedRatio(float speedRatio, char* objData);
extern uint32_t setGameFlagForGameObj(uint64_t obj);
extern uint32_t bgmAutoStart(uint32_t voiceSetup, uint32_t attr, uint64_t hook, uint32_t hookArg);
extern int DldSysUndefSymbol;  // Global marker value for null object
extern std::int32_t _gameFlagChk(uint32_t flagId);
extern void createScrEventDemoManager(int p1, int p2, int p3, int p4, int p5, int p6, int64_t p7, int p8, int p9,
                                      int p10, int p11);
}  // namespace gamecore
