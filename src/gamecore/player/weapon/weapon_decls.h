#pragma once

#include "../../gamestat/game_flags.h"
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../ios/isys_accessors.h"
#include <cstdint>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId,
                                int32_t flags);  // 0x40237578
}

namespace gamecore {

// Weapon entry in the weapon table
// From setIsWeapon: weapon table entries are 0x1c bytes each
constexpr int WEAPON_ENTRY_SIZE = 0x1c;
constexpr int WEAPON_FLAG_OFFSET = 0x04;  // omake flag ID at entry+4
constexpr int WEAPON_COUNT = 9;           // weapons 1-9
constexpr int WEAPON_PICKUP_ID = 9;       // SCRPlayerPickUp sets weapon to 9

// Forward declarations for player weapon script functions
extern std::int32_t setIsWeapon(std::int32_t weaponId, int enable);
extern void scrRun();
// GAMEUTIL_get_1p_left_analog_input_extend: returns floats, not words.
// The only host body lives in gamecore::player_input_leaves_re.
extern void GAMEUTIL_get_1p_left_analog_input_extend(float* outX, float* outZ, float thresh, int32_t mode);
// UNRECOVERABLE: GPR/FP pools are independent on PS2; argument order undecidable.
// CHOICE = sightPtr first; tie-breaker: the definition in sight_on_doit.h.
extern "C" void doit_nico_sight_on(uint32_t sightPtr, float range, float inX, float inZ);
extern int32_t get_predict_hit_position_nico_sight_on(float* outVec4, const char* basePtr);  // 0x40164D78
extern void sprWeaponSetMarker(const uint8_t* pos, const uint8_t* dir, int enable);
extern void get_sight_on_cntrl_param_player_expression(uint32_t* p1, uint32_t* p2, uint32_t* p3, uint32_t* p4,
                                                       uint32_t* p5, uint32_t* p6, uint32_t* p7, uint32_t* p8,
                                                       uint32_t* p9, uint32_t* p10, uint32_t* p11, uint32_t* p12,
                                                       uint32_t* p13, uint32_t* p14, uint32_t* p15, uint32_t* p16,
                                                       uint32_t* p17, uint32_t* p18, uint32_t* p19, void* param20);
extern std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlLR_bool();
extern std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlUD_bool();
extern float GAMEUTIL_get_sight_on_angle_vel_ratio_float();
extern void set_option_parameter_nico_sight_on(float angleVelRatio, int sightPtr, uint64_t reverseLR,
                                               uint64_t reverseUD);
extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);
extern void SCRSetupArrow1ByPlayer2(std::int32_t param1, uint32_t weaponId, uint8_t* direction, uint8_t* position);
extern uint32_t loadObj(int objDef, void* params, uint32_t p3, uint32_t p4, int p5, int p6);
extern void fadeout_weakpoint_effect();
extern int DldSysUndefSymbol;

}  // namespace gamecore
