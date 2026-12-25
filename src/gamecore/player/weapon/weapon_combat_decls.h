#pragma once
#include "weapon_decls.h"
#include <cstdint>

extern void _omakeGetFlagCls(int flagClass);

namespace manager {
int32_t GetCollisionDBNext3Direct(int32_t* out, const int32_t* collResult);  // 0x40296248
}

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {
extern std::int32_t _omakeSelectFlagChk(int flag_index);
extern "C" void CancelSwordEffect();
// UNRECOVERABLE: a1's signedness in setWeaponSpriteStatus; body only computes a1-1.
// CHOICE int32; tie-breaker: the C-linkage definition in weapon/weapon_sprite_status.h.
extern "C" void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);
extern void _omakeSelectFlagCls(int flagClass);
extern uint64_t nico_GetGeometryPointerAttr(void* geoPtr);
extern void ColCont2_Release(char* colContPtr);
inline void player_resetHangPointWork(int workPtr);
inline void player_resetAvoidDangerCliffWork(std::int32_t param1, int workPtr);
void unloadObj(int objHandle);
extern void nico_ResetCharacterObjFallDownInfo(std::int32_t param1);
extern void nico_resetHorseRidingStatusForHorse(void* horseObj);
inline void player_resetSlipEffect(uint64_t unusedPlayerObj, int* slipEffectObj);
extern void nico_getOmakeItem(uint32_t itemObj, uint32_t owner);
extern void begin_nico_sight_on(float range, uint32_t sightWork, uint32_t target, uint32_t buttonCtx);
inline bool _SCRGetCollisionTwoBoneRay(::manager::GeometryPointer* outResult, int32_t nodeId1, int32_t nodeId2,
                                       int32_t collisionCtx, int32_t charObjHandle, void* callbackOrFilter,
                                       void* userArgOrParam);
extern void resetAttackPower();
extern int getSelectWeapon();
extern void setHorseForceScriptKey(uintptr_t horseObj, uintptr_t keyData);
extern int32_t GAMEUTIL_get_boss_interest_position(uint8_t* outPos, int32_t which);
int32_t GAMEUTIL_get_horse_obj();
extern void CompletePlaneD(float* plane, const float* point);
extern int* g_parachuteConfigPtr;   // iRam00000000 in decompiler
extern uint32_t g_timeScaleGlobal;  // uRam40100210
}  // namespace gamecore
