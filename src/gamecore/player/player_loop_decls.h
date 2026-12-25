#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "player_start.h"                          // re:: import/EE-window/status helpers
#include "player_collision_update.h"               // LANE A: MVHIST_Update / ColCont_Update / ColCont2_Update
#include "../../kernel/math/ios_math_constants.h"  // ZeroPoint / YUnitVector (KERNEL 0x40033080 / 0x40033060)
#include "../../kernel/math/vu0_intrinsics.h"      // vu0::vec4f / load / vsub / vmul (VU0 dist math)

namespace manager {
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                       std::int32_t flags);
}
namespace gamecore {
extern std::uint8_t* const gcGlobalVar;
}

namespace gamecore {

void torchExtinguished(void* obj);
inline std::uint32_t chkMotionList(int motionId, int motionList);                // 0x4011B218
std::int32_t _omakeSelectFlagChk(int id);                                        // 0x40113A08
inline void clearLWSAndSetupWeapon(std::int32_t lwsObj, std::int32_t weaponId);  // 0x40170370
inline std::int32_t SCRGetCollision(::manager::GeometryPointer* outGeometry, void* startPos, void* endPos,
                                    void* colGroup);                                              // 0x4013D000
inline std::int32_t get_predict_hit_position_nico_sight_on(float* outVec4, const char* basePtr);  // 0x40164D78
inline void sprWeaponSetMarker(const std::uint8_t* pos, const std::uint8_t* dir, int enable);     // 0x401B49C8
namespace player_input_leaves_re {
inline void GAMEUTIL_get_1p_left_analog_input(float* outX, float* outZ);  // 0x401087C8
inline void GAMEUTIL_get_1p_left_analog_input_extend(float* outX, float* outZ, float thresh,
                                                     std::int32_t mode);  // 0x401087F0
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlLR_bool();         // 0x40108388
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlUD_bool();         // 0x401083B8
}  // namespace player_input_leaves_re

namespace player_start_re {}  // namespace player_start_re
}  // namespace gamecore

#ifndef AOM_PLH_LINK_DECLS
#define AOM_PLH_LINK_DECLS 1
extern "C" {
std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx, std::uint32_t skelFocus);
std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                         const std::uint8_t* worldP);
std::int64_t GAMEUTIL_is_swimming_now(std::uint64_t obj);
std::int64_t chkPossessWeapon(std::int32_t weaponId);
std::int32_t selectWeaponNext(std::int32_t cur);
std::int32_t selectWeaponBefore(std::int32_t cur);
float GetWeaponRange();
std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);
void doit_nico_sight_on(std::uint32_t sightPtr, float range, float inX, float inZ);
void get_sight_on_cntrl_param_player_expression(float*, std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                std::uint8_t*);
float GAMEUTIL_get_sight_on_angle_vel_ratio_float();
std::int32_t updatePowerWork(float heapupRate, float heapup2Rate, float jumpupRate, std::uint32_t obj);
}
#endif  // AOM_PLH_LINK_DECLS

namespace gamecore {
namespace player_start_re {

namespace plh_link {
// -- non-conflicting GAMECORE script/util/sight/weapon family (global-C decls above) --
using ::_SCRSetupLWSWithTargetNodeParent;
using ::_SCRStartLWS;
using ::CheckUnderVariableXZSurface;
using ::GAMEUTIL_is_swimming_now;
using ::gamecore::player_input_leaves_re::GAMEUTIL_get_1p_left_analog_input;
using ::gamecore::player_input_leaves_re::GAMEUTIL_get_1p_left_analog_input_extend;
using ::gamecore::chkMotionList;
using ::chkPossessWeapon;
using ::selectWeaponNext;
using ::selectWeaponBefore;
using ::manager::sePlaySystemSound;
using ::gamecore::_omakeSelectFlagChk;
using ::GetWeaponRange;
using ::is_doing_nico_sight_on;
using ::doit_nico_sight_on;
using ::get_sight_on_cntrl_param_player_expression;
using ::gamecore::player_input_leaves_re::GAMEUTIL_get_sight_on_reverse_cntrlLR_bool;
using ::gamecore::player_input_leaves_re::GAMEUTIL_get_sight_on_reverse_cntrlUD_bool;
using ::GAMEUTIL_get_sight_on_angle_vel_ratio_float;
using ::gamecore::clearLWSAndSetupWeapon;
}  // namespace plh_link
}  // namespace player_start_re
}  // namespace gamecore
