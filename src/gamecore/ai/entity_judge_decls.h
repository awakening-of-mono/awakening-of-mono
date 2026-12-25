#pragma once

#include "../ios/isys_accessors.h"

#include "../../kernel/math/vu0_intrinsics.h"

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Declared above `namespace gamecore {` so these name ::manager, not gamecore::manager.
namespace manager {
uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float f12, float f13);
}
namespace manager {
void ExecCharaGeometry(int64_t charObj, void* viewPos);
int64_t ExecScriptLwsOrientClass(float frame, int32_t lwsObj, int32_t cameraObj, float invFrame,
                                 const float* orientVec);
float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v);
}

namespace gamecore {

extern uint32_t gcGameDelta;
extern int32_t DldSysUndefSymbol;

uint32_t StageManagerCheckAreaExist(const float* position);

void* get_main_cameraman_camera_obj();

// Parameter 1 is dead: 0x4018C3F0 forwards a1 to GetDamageClass and every call site passes a0 = 0.
inline int32_t AI_CheckDamage_Impact(int32_t unread, void* obj);

// `inline` to match the definitions: a non-inline declaration of an inline-only function makes MSVC emit the body.
inline float AI_GetAccelA3(float vel, float pos0, float pos1, float accel, float time, float endVel);
// B3 is not A3's order: B3 (0x4018B3E0) takes accel in f13 and the position pair in f14/f15.
inline float AI_GetAccelB3(float vel, float accel, float pos0, float pos1, float time, float endVel);
inline float AI_GetAccelC3(float vel0, float vel1, float pos0, float pos1, float accelB, float time);
inline void AI_GetAccelA3XYZ(float time, float* out, const float* vel, const float* pos0, const float* pos1,
                             const float* accel, const float* endVel);
inline void AI_GetAccelB3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                             const float* pos1, const float* endVel);
inline void AI_GetAccelC3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                             const float* pos1, const float* endVel);

inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);

extern "C" {}
void deleteUserPathWork(int pathWorkAddr);
void Kite_ResetEventFrameCheck(KiteEventCheck* kiteWork);
int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b);
extern "C" {
void AI_UpdateLeaderPathWork(uint8_t*, uint8_t*);
void AI_UpdateChildPathWork(uint8_t*);
}
inline int32_t AI_CheckNearArrow(uint32_t* outPos, uint8_t* checkPos, uint8_t* work);
inline int32_t AI_GetCurMotionKind(int32_t objHandle);  // ai/ai_util/damage_checks.h
}  // namespace gamecore
