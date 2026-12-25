#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ios/isys_accessors.h"
#include "../nico/sight_on.h"

#ifndef GAMECORE_ISYS_OFFSETS_DEFINED
#define GAMECORE_ISYS_OFFSETS_DEFINED
namespace gamecore {
constexpr int OBJ_TYPE_OFFSET = 0x360;       // confirmed: GAMEUTIL_is_player_obj/horse/boss
constexpr int RIDING_PARENT_OFFSET = 0x940;  // confirmed: GAMEUTIL_get_riding_horse_object
}  // namespace gamecore
#endif

// Forward declarations for functions / globals from files that include this one
// (including them here would create circular dependencies).

extern int32_t& g_currentHorseCharaId;  // 0x40209754

// --- stage manager: include stage_manager.h for stagemanager_loadstagecore/unloadstagecore ---
#include "../stage/stage_manager.h"

// Accessor: inline returning reference to static int32_t (addr 0x4023cc7c).
inline int32_t& g_currentHorseAccessoryId() {
    static int32_t id = 0;
    return id;  // 0x4023cc7c
}

// Exact port of gStatUnloadHorseChara (PREVIEW GAMECORE 0x401171B8)
namespace gamecore {
inline void gStatUnloadHorseChara() {
    const int32_t horseStage = g_currentHorseCharaId;  // 401171c8 lw v1,0(s0)
    if (horseStage != 0) {
        stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(horseStage)));
    }
    g_currentHorseCharaId = 0;  // 401171e0 sw zero,0(s0)
}
}

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* obj);  // MANAGER 0x4024CBB8
// MANAGER 0x402061E0, body manager/game_util/extend.h.  Declared at manager scope because that
// is where the one body lives; the argument ORDER carries the UNRECOVERABLE note there.
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
void getDivideVectorValue(float* outX, float* outY, float* outZ, const float* input, const float* axisX,
                          const float* axisY, const float* axisZ);
inline void SaveLayoutObjGroupAllGeo();
inline void SetCharacterObjControlBypassFunc(uint8_t* obj, uint32_t funcPtr);
}

// KERNEL 0x4000CA08, body kernel/math/ios_matrix.h, at GLOBAL scope.
void iosInverseMatrix(uint8_t* dst, const uint8_t* src);
inline void SetObjectGeo(uint64_t obj, uint64_t rootQuat, uint8_t* geoSource);

namespace gamecore {

// --- NICO script VM ---
extern void scrRun();
extern void scrRunM(int frames);

// --- NICO work alloc / ctrl ---
// Canonical signatures (void* parameter forms).
// horse_control.h uses uintptr_t for these; call sites below cast as needed.
extern void* _SCRMallocAlign(void* memory, int size, int align);
extern uintptr_t getEditWorkInitData(uint32_t param);
extern void initScriptDataSystem(void* obj, uint32_t scriptData);
extern void setSearchRadius(float radius, int pathWork);
extern void setForceRouteAttrPathWork(uint8_t* pathWork, int attr);

// --- bridle / cloth ---
extern void nico_setHorseBridleTerminalParentPoint(float p1, int p2, void* p3, void* p4,
                                                   void* p5);  // f12: 0x40156448 `mov.s f20,f12`
extern void nico_resetHorseBridleTerminalParentPoint(int param);
extern void nico_setHorseBridleType(int param, int type);
extern void nico_setHorseBridleDoubleShort(std::int32_t obj);
extern void nico_setHorseBridleLeftLong(std::int32_t obj);
extern void nico_setHorseBridleDoubleLong(std::int32_t obj);
extern void nico_resetHorseRidingStatusForHorse(void* horseObj = nullptr);
extern void nico_setHorseRidingStatusForHorseIndep(uint32_t p1, uint64_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                   uint32_t p6);
extern void nico_setHorseBridleTerminalParentPointIndep(uint32_t p1, uint64_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                        uint32_t p6);
extern void SetClothWorkDispFlag(int obj, int p2, int p3);
extern void SetClothSingleFixedChainLeafFixGeometryPointer(int p1, void* p2);
extern void SetClothSingleFixedChainLeafFixNodeOffset(int chain, int offset);

// --- horse riding status ---
extern void nico_setHorseRidingStatusForHorse(float p1, uint64_t horse, uint64_t bridle, uint32_t p4,
                                              uint32_t p5);  // f12
extern std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);

// --- GAMEUTIL standalones (canonical 1- or 2-arg PS2 ABI forms) ---
// These coexist with the parameterized definitions above in the same ns.
// The calls at lines ~1196/1203/1209/1295/1304/1309 target these extern forms.
extern int64_t GAMEUTIL_is_player_obj(uint32_t object);
extern int32_t GAMEUTIL_get_riding_horse_object(uint32_t object);
extern "C" int32_t GAMEUTIL_is_player_obj_standing_on_horse(uint32_t obj);  // canonical 1-arg form
inline std::int64_t GAMEUTIL_get_horse_move_status(std::uint8_t* outStruct, std::uint32_t horse);  // 0x40109020

extern float getHorseInterpSpeed(void* obj);

// --- SCR / script accessors ---
struct SCRDataCtrlWork;
extern SCRDataCtrlWork* getSCRDataCtrlWork(void* param);
extern void SCRRequestMotionDirect(std::uintptr_t object, std::uintptr_t motion);
extern int getSScriptWork();

extern void _initBaseMoveTmpWork(void* obj, uint32_t* baseMoveWork, uint32_t* param2, void* param3);
extern uint32_t _compPassagePos(uint8_t* baseMoveWork);
extern void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius);

// --- stage / area ---
inline uint32_t StageManagerCheckAreaExist(const float* position);  // 0x40127E60

}  // namespace gamecore

namespace manager {
struct LayoutClass;
}  // namespace manager
inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);

namespace gamecore {
extern bool setLockPassageWork(int param3, uint16_t value);

extern void ColCont2_Release(char* colCont);

// --- player sub-systems ---
extern void player_resetHangPointWork(int work);
inline void player_resetAvoidDangerCliffWork(std::int32_t obj, int work);
inline void player_resetSlipEffect(uint64_t unusedPlayerObj, int* slipEffectObj);

using ::manager::SaveLayoutObjGroupAllGeo;  // MANAGER import (reloc 4011991c / 401169a4)

using ::manager::SetCharacterObjControlBypassFunc;  // 0x40242D30 (0x4024B738 is interior)

// --- gameflow / boss (used by SCRConditionHorseForceStandby etc.) ---
extern std::int32_t gameflowGetJumpSekiban();
extern void gameflowSetJumpSekiban(uint32_t value);
extern int bossStatGetActiveBoss();

// --- demo / riding reset ---
extern void nico_ResetPlayerHorseRidingControl(uint64_t obj);

// --- horse path collision group ---
extern uint32_t& g_horsePathColiGroup;

// --- KERNEL math ---
// iosGetCosf is available via using-declaration from kernel::iosGetCosf

// --- object lookup (returns object pointer from data ptr) ---
// Canonical void* return form used by SCRConditionHorseParentColAttr.
// The void-return form is a separate MANAGER overload.

// ============================================================
// End forward declarations
// ============================================================
}  // namespace gamecore
