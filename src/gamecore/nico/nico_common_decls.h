#pragma once

#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <cstdio>  // AOM_DIAG_MANTLE verify probe (fprintf/stderr)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ios/isys_accessors.h"
#include "../ui/option.h"

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}
extern float gcAnimeTimeScaleRate;
namespace gamecore {
inline float GetGameAnimeTimeScaleRatio();  // boot/game_time_scale.h, 0x4010B808
}
extern float GetCurrentGameAnimeTimeScaleRatio();
extern void ChangeGameAnimeTimeScaleRatio(float target, float speed);
// GetLayoutClass: no call site in this file; the global-scope re-declaration that stood here
// named ::GetLayoutClass(int), which nothing defines.  Callers qualify ::manager::.
namespace manager {
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
}
inline uint32_t& nicoIkLegId =
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::nicoIkLegId));  // .bss+0x6490

namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
}  // namespace manager

// IK-work globals
extern float g_neg_value_for_quat;

namespace manager {
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // MANAGER 0x40237548
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId,
                                int32_t flags);  // MANAGER 0x40237578
}

// Pin-attack IK work globals (from src/gamecore/wildlife/small_animals.h pattern)
// Player parachute globals
extern int* g_parachuteConfigPtr;
extern uint32_t g_timeScaleGlobal;
// unloadObj: gamecore/stage/stage_layout_geometry_pointer.h
extern uint32_t loadObj(int linkRef, void* params, uint32_t p3, uint32_t p4, int p5, int p6);
extern void nico_ResetCharacterObjFallDownInfo(std::int32_t param1);

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* obj);  // MANAGER 0x4024CBB8
}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void createUserPathWork(float p1, float p2, std::uintptr_t obj, std::uintptr_t path, std::int32_t index);
}
// Scope: the one body is `gamecore::setAttainRangeData`
// (script/script_tasks/attainment_setters.h).
namespace gamecore {
extern void setAttainRangeData(float p1, float p2, float p3, float p4, std::intptr_t path, const void* range);
}
namespace gamecore {}
extern void createHumanCtrlWork(std::uintptr_t obj, std::uintptr_t ctrl, uint32_t p3, std::uintptr_t path);
namespace gamecore {
inline void setAttainModePathWork(std::intptr_t pathInfo, std::uint32_t mode);
}
// 0x401DF3E0 is `jr ra` / `sw a1,4(a0)`: a0 is the base-move-work pointer, a1 a 32-bit word.
// Spelled exactly as its one definition, gamecore::_setExecBaseMoveWork(void*, std::uint32_t)
// -- which is in `namespace gamecore`, not global.
namespace gamecore {
void _setExecBaseMoveWork(void* baseMoveWork, std::uint32_t value);
}
namespace gamecore {
inline void setDashHumanCtrlWork(int humanCtrlWork, std::uint32_t dash);
}
namespace gamecore {
inline void setExecGazeIKWork(::manager::CharacterClass* aiWork, std::uint32_t exec);
}
// UNRECOVERABLE: pointer-vs-float ORDER (independent GPR/FP pools).  CHOICE: pointer first,
// which is what the canonical body and script/guard_ai_tasks.h (setupPathControlWork) already chose.
namespace gamecore {
void setGoingAngleGazeIKWork(::manager::CharacterClass* aiWork, float goingAngle);
}
namespace manager {
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);
}
namespace gamecore {
inline void setFollowModePathWork(::gamecore::UserPathWork* work, int value);
}

namespace manager {
int32_t getClothDynamics(float dt, float param2, uint8_t* clothNode, uint8_t* objData, int32_t forceDriveFlag,
                         uint32_t constraintCallback, void* clothParams);
// Neck-fit IK helpers (nico_neckFitToParentInvDirIK / …BankReverse).  The IK's
// GetCharacterClass import resolves to the MANAGER 0x402419e0 body (obj+0x90 = cc);
// the geometry-pointer-graph accessors are the MANAGER 0x402ac8c8 / 0x402ac908 ports.
int32_t GetGeometryPointerObjectParentNodeId(::manager::GeometryPointer* geoRef);  // 0x402ac908
}

extern void* getFreeModeRevControlUD();
extern void* getFreeModeRevControlLR();
extern void* getFreeModeRevAngleVelRatio();
extern void* getSightOnRevCntrlUD();
extern void* getSightOnRevCntrlLR();

// fRam40100210 — game time scale (delta time per frame)

// MotSpdCtrl constants (from src/gamecore/game_util.h — defined as constexpr there)
// Guarded to avoid redefinition when game_util.h is also in scope.
#ifndef MOTSPD_CONSTANTS_DEFINED
#define MOTSPD_CONSTANTS_DEFINED
constexpr float MOTSPD_TWO_PI = 6.283185f;
constexpr float MOTSPD_PI = 3.1415925f;
constexpr float MOTSPD_INV_PI = 0.31830987f;
#endif

// kernel::iosGetCosf — cosine helper used by MotSpdCtrl_Update
namespace kernel {
float iosGetCosf(float rad);
// GetQuaternionByAxisDirZY (KERNEL 0x4000dc80) — canonical inline in src/kernel/math/quaternion.h.
// Forward-declared here so nico_playerMantleOverBodyConstraint's constraint solve can call it (the inline body is pulled
// into this TU by the boss/ai headers).
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
// SetQuaternionByAxisRotateVWithNoRegularize (KERNEL 0x4000f9d8) —
// canonical inline in src/kernel/math/quaternion.h (pulled into this TU by the tail includes,
// same as GetQuaternionByAxisDirZY above).  q = (axis*sin(angle/2), cos(angle/2)); axis must be unit.
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b, const float* fallbackAxis);
}  // namespace kernel

// g_nowExecEventScriptObj
extern uint32_t& g_nowExecEventScriptObj;

namespace gamecore {}  // namespace gamecore
