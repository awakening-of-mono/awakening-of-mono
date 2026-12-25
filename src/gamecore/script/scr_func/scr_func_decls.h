#pragma once

#include <cstdint>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/kernel.h"
#include "../../../link/extern_c_forward_decls.h"
#include "../../ios/isys_accessors.h"

// GetCollisionDBAttributeAdr at GLOBAL scope so it is ::manager:: and not gamecore::manager::.
// MANAGER preview 0x402A0860 (relocated 0x400F0860), arity 1, returning an ADDRESS. The program's
// only definition is ?GetCollisionDBAttributeAdr@manager@@YAHH@Z (dumpbin over all 307 objects).

extern void* getGoalPointDataByAreaIdx(void* obj, std::uint32_t idx, std::int32_t areaIdx);

inline std::int32_t getPointPosFromEvent(int pathInfo, std::int16_t eventId, void* outPos);

namespace gamecore {

extern int32_t DldSysUndefSymbol;
extern void _gameFlagSet(int bit_index);
extern void _gameFlagCls(uint32_t flagId);
extern std::int32_t _gameFlagChk(uint32_t flagId);
extern void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);
extern void setAttainmentObj(intptr_t scrWork, intptr_t obj);
extern void setAttainmentObjAndOffset(intptr_t scrWork, intptr_t obj, const void* offset);
extern void resetPassageWork(::gamecore::UserPathWork* scrWork);
// UNRECOVERABLE: the ORDER of the float against the three GPRs.  PS2 EABI draws GPR and FP
//   argument registers from independent pools, so (float,a0,a1,a2) and (a0,a1,a2,float) compile
//   to byte-identical words.  CHOICE: the DEFINITION's order, GPRs first -- the tie-breaker
//   prescribed for this class, and the same call it makes into SCRCharaTurnDirectInput
//   (0x401DDFEC, a0=s1 with `neg.s f12,f21` in the delay slot) has its order recorded the same
//   way.  The two call sites are migrated to match.
// ⚠ `inline` HERE IS LOAD-BEARING, and so is it on the five other lines in this file that carry
// it.  Each of those names a definition that is itself `inline`, and a NON-inline redeclaration
// of an inline definition FORCES OUT-OF-LINE EMISSION in this TU, dragging in that body's whole
// callee graph.  MEASURED 2026-09-05, both ways, by a dumpbin diff over main.obj: spelling this
// group `extern` took undefined externals from 845 to 875 (+30) -- updateUserPathWorkEx alone is
// 492 instructions and pulled in ~25 unresolved path-work callees -- while `inline` gives +0.
// `inline` still closes the phantom: the declaration and the definition become the SAME entity,
// which is the whole point.  It just does not ask the compiler to emit anything.
// Lines still spelled `extern` below are untouched by this pass and are NOT asserted correct.
inline int _sendProgramRotInput(uint8_t* scriptObj, uint8_t* dataPtr, uint8_t* inputVec, float param);
extern void forceSetPerceptionWork(void* selfObj, uint32_t* perceptionWords);
extern void setSearchRadius(float radius, int pathWork);
// UNRECOVERABLE: whether the float precedes or follows the three GPR arguments.  The binary reads
// a0/a1/a2 (0x401DF938/5C banked, 0x401DF9B0 `sw a0,192(sp)`) AND f12 (0x401DF9A0 `mfc1 s4,f12`),
// so both EABI pools are non-empty and the two orders emit byte-identical PS2 code.  CHOICE: the
// BODY's order (float last).  Tie-breaker -- the body is the only real port, so this spelling
// needs no edit to a file no translation unit compiles.  (The previous choice, "float first,
// because every site already agrees", was refuted by the body, which does not.)
inline int getHitPosWayCollision(uint32_t collisionDb, uint8_t* outPos, uint8_t* startPos, float scaleFactor);
inline uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const uint32_t* strPtr);
inline void stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(const uint32_t* stageStrPtr,
                                                                     uint64_t targetObj);  // 0x401286B0
inline void setPerceptionParam(uint32_t* perceptionWork, uint32_t objectParam);
extern std::int32_t execCondition(uint64_t obj, uint64_t conditionList);
extern int getDPGroupID(void* selfObj, void* dpRelateRef);
extern void setUserPathGroupID(int pathWorkRaw, uint32_t groupId0, uint32_t groupId1);
extern std::int32_t ColCont2_IsColStatus(int32_t colCont, uint64_t statusA, uint64_t statusB);
// GetGeometryPointerSurfacePlane (MANAGER 0x402AC758) is NOT declared here: `void* (void*)` at
// gamecore scope named an entity with no body anywhere.  Its call sites are root-qualified onto
// manager/geometry/geometry_pointer/geometry_pointer_position.h.
extern void setGpCalcDist(float gpCalcDist, int pathWorkRaw);  // f12, not a0 -- 0x401DD4B8 `swc1 f12,15444(a0)`
extern void execSCRBaseFunc(void* param1, void* funcIdPtr);
inline void setEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attr);
inline void unsetEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attr);
extern void allResetLineAttr(intptr_t scrWork);
// setSCRGazeStatus — now inline in set_scr_gaze_status.h
// Signature: void setSCRGazeStatus(int32_t obj, intptr_t workBase, intptr_t handle)
inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
extern float calcProgRotRatio(float p1, float p2, float p3, float p4, float p5);
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);
struct PassageWork;
extern ::gamecore::PassageWork* getPassageWork(void* pathWorkBytes, uint32_t passageIndex);

}  // namespace gamecore
