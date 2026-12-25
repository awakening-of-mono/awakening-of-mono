#pragma once

#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/platform/platform_backend.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

// Forward declarations
extern std::uintptr_t _SCRMallocAlign(std::uintptr_t memory, uint32_t size, uint32_t align);
extern std::uintptr_t getEditWorkInitData(std::uint32_t obj);
extern void initScriptDataSystem(std::uintptr_t obj, uint32_t scriptData);
extern void setSearchRadius(float radius, std::uintptr_t pathWork);
extern void setForceRouteAttrPathWork(std::uintptr_t pathWork, int attr);
extern void scrRunM(int frames);
extern void nico_setHorseBridleTerminalParentPoint(float xOffset, int p2, void* p3, void* p4,
                                                   void* p5);  // f12
extern void nico_resetHorseBridleTerminalParentPoint(int param);
extern void nico_setHorseBridleType(int param, int type);
extern void nico_setHorseBridleDoubleShort(std::int32_t obj);
extern void nico_setHorseBridleLeftLong(std::int32_t obj);
extern void nico_setHorseBridleRightLong(std::int32_t obj);
extern void nico_setHorseBridleDoubleLong(std::int32_t obj);
extern void nico_resetHorseRidingStatusForHorse(void* horseObj = nullptr);

// External declarations (use existing names to avoid conflicts)
extern int32_t DldSysUndefSymbol;

// charaAIActionForceSlowDown (0x40152910): character/chara_aiaction_decision.h.
// External dependencies for updateHorseCtrlWork
extern void _initBaseMoveTmpWork(void* obj, uint8_t* baseMoveWork, uint8_t* param2, uint8_t* param3);
extern uint32_t _compPassagePos(uint8_t* baseMoveWork);
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);
extern void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius);
extern bool setLockPassageWork(int param3, uint16_t value);
extern void SetObjectGeo(uint32_t param1, uint32_t param2);
inline uint32_t StageManagerCheckAreaExist(const float* position);  // 0x40127E60
extern void CalcFootVec(uint8_t* outVec, uint8_t* point, uint8_t* lineStart, uint8_t* lineEnd);
extern float CalcDistancePointAndLine(uint8_t* point, uint8_t* lineOrigin, uint8_t* lineDir);

}  // namespace gamecore

#include "horse_common.h"
// === end transitional wrapper ===
