#pragma once

#include <cstdint>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/platform/platform_backend.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp — sub-64KB main-RAM globals (existSoundBow 0x5d24, bgmScriptRecvSoundSignal 0x4cb0)
#include "../../ios/isys_accessors.h"

namespace kernel {
float iosGetCosf(float rad);
inline void isysSleepSubThread();
inline int32_t isysGetThisSubThread();
}

// Global scope: the body (path/point_data_by_area_idx.h) is outside namespace gamecore.
extern void* getGoalPointDataByAreaIdx(void* obj, std::uint32_t idx, std::int32_t areaIdx);
// Arity 1: a1 is written before it is read (MANAGER 0x402DF728).
namespace manager {
std::int32_t GetDamagerClassDamageSheetType(std::uint8_t* damagerClass);
}
// Must stay above `namespace gamecore`: inside it these would declare gamecore::manager::...
namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                std::int32_t flags);
void MakeGeometryPointerCollisionInfo(float p1, float p2, ::manager::GeometryPointer* out, const float* localPos,
                                      const std::int32_t* collResult);
}  // namespace manager

// Global scope: both bodies are at global scope.
extern uint32_t changedAPIndex(void* charaObj, void* scrWork);
extern int32_t changedGPIndex(void* charaObj, void* scrWork, uint32_t groupID);

namespace gamecore {

// ---- Forward declarations (canonical signatures) ----
extern int32_t DldSysUndefSymbol;
extern int getPlayerColCont2(uint32_t param);
extern bool ColCont2_IsParentObj(void* colCont2, int objPtr);
extern std::int32_t ColCont2_IsColStatus(int32_t colCont2, uint64_t param2, uint64_t param3);
extern std::int32_t execCondition(uint64_t obj, uint64_t conditionList);
extern uint64_t nico_GetCharacterAttackedGPAttr(void* charaObj, uint64_t attrMask);
extern void SCRGetTargetPosXZDirOnMyCtrlGeo(float* out, uint64_t charObj, const float* pos);
extern uint32_t getLastPassagePointIdx(::gamecore::UserPathWork* scrWork);
extern uint32_t getLastPassageAreaIdx(::gamecore::UserPathWork* scrWork);
extern void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
extern uint32_t getNowPassagePointIdx(::gamecore::UserPathWork* scrWork);
extern uint32_t getNowPassageAreaIdx(::gamecore::UserPathWork* scrWork);
struct PassageWork;
extern ::gamecore::PassageWork* getPassageWork(void* scrWork, uint32_t idx);
extern intptr_t getConnectPPointIdx(void* scrWork, uint32_t pointIdx, uint32_t areaIdx);
extern int getPPointPasasgeNum(uint8_t* scrWork);
extern int32_t getPassageNum(void* scrWork);
extern int getPathStatus(::gamecore::UserPathWork* pathWork);
// int32_t, not `long`: must match the other declarations' spelling (C2371/C2556 otherwise).
extern int32_t getPathExFinish(void* scrWork, int param);
extern int getDPGroupID(void* selfObj, void* dpRelateRef);
// UNRECOVERABLE: a2 and a3 reach only `bne a2,v0` / `beq a3,v0` -- equality tests -- so their
// width and signedness are undecidable from the disassembly (the getPathColiGroupByType
// precedent).  CHOICE, tie-broken by the DEFINITION: `uint32_t` for both.  It is exact for the
// one live caller, which sets a3 with `addiu a3,zero,-1` at 0x401FC61C and is compared against a
// sign-extending `lw`, so the 32-bit and 64-bit comparisons agree.
extern uint32_t changedDPGroupID(const void* selfObj, const void* scrWork, uint32_t groupID, uint32_t mask);
extern bool getWayFinish(int scrWork);
extern int32_t gStatGobjDispGflagChk(int flagId);
extern void setAttainRangeStruct(int pathWork, uint64_t* stackStruct);
// `inline` is required: the definition is inline and lands later in this TU; a plain extern emits the COMDAT eagerly (LNK2019).
inline void execPointListSort(void* pathWork, void* list, void* pos);
// GAMECORE 0x401DB2E0: eight integer arguments, no floats (slots 1 and 6 are pointers).
extern int32_t getNearPoint(void* pathWork, int32_t mode, int32_t* outPointIdx, int32_t* outAreaIdx, void* list,
                            void* refPos, int32_t searchMode, int32_t pass);
extern uint8_t getTorchInfo(uint32_t obj);
inline uint16_t stagemanager_checkstageAlreadyLoadedByStrptr(const uint32_t* strPtr);
// Never open `namespace manager {` here: inside namespace gamecore it creates gamecore::manager and shadows ::manager.
extern void* get_main_cameraman();
extern std::intptr_t CheckSCRCharaAIWorkPtr(void* obj);
extern std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);
extern std::int32_t equipmentInvisibilityCloak();
extern uint64_t GetSwordFlareHitPlaneAttribute();
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* worldP);

// Exact port of AtkThreeRayJudgeFuncCallBack (PREVIEW GAMECORE 0x401FE400):
// UPGRADED: mods -- AtkThreeRayJudgeFuncCallBack is hookable
//   Calls GetCollisionDBAttributeAdr with the forwarded a0, then tests the 64-bit attr; there is no null test.
inline bool AtkThreeRayJudgeFuncCallBack(int32_t collResult) {
    AOM_MOD_HOOK(AtkThreeRayJudgeFuncCallBack, collResult);
    const uint64_t attr =
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    return (attr & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcBossAttackWall;
}
}  // namespace gamecore
