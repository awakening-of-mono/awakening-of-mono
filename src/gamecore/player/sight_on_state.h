#ifndef AOM_PLAYER_REROUTE_SHIMS_RE_H
#define AOM_PLAYER_REROUTE_SHIMS_RE_H

#include <cstdint>
#include <cstring>

namespace manager {
int GAMEUTIL_get_motion_kind(int charClassPtr);                    // (#14)
int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);       // game_util.h:175      (#40)
float GAMEUTIL_get_difference_yaw_and_yaw(float a, float b);       // game_util.h:421      (#41)
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float a, float b);  // game_util.h:5689     (#42)
int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out,
                                            const float* dir);         // game_util/pitch.h (#44)
float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);  // game_util.h:449  (#45)
int32_t sePlaySystemSound(int32_t soundId);                            // collision.h:1401     (#17)
}

namespace gamecore {
uint32_t chkMotionList(int p1, int p2);                      // (#15)
uint32_t StageManagerCheckAreaExist(const float* position);  // (#29)
int32_t get_predict_hit_position_nico_sight_on(float* outVec4,
                                               const char* basePtr);  // (#20)
void sprWeaponSetMarker(const uint8_t* pos, const uint8_t* dir,
                        int enable);  // (#21)
namespace player_input_leaves_re {
void GAMEUTIL_get_1p_left_analog_input(float* outX, float* outZ);                                     // (#48)
void GAMEUTIL_get_1p_left_analog_input_extend(float* outX, float* outZ, float thresh, int32_t mode);  // (#49)
int32_t GAMEUTIL_get_sight_on_reverse_cntrlLR_bool();                                                 // (#50)
int32_t GAMEUTIL_get_sight_on_reverse_cntrlUD_bool();                                                 // (#51)
}
namespace player_motioncol_leaves_re {}
}

namespace manager {
void GetMotionNodeQuaternionPosWithFlags(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId,
                                         int nodeIdx, int flags);
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
int32_t sePlay(int32_t soundID);  // manager/audio/se_request.h (#17 sub)
}

extern "C" {

// #22 is_doing_nico_sight_on — RE of the 3-insn leaf 0x40164C70:
//   lw v0,0(a0); jr ra; sltu v0,zero,v0  =>  return (*(u32*)a0) != 0.
// Exact port of is_doing_nico_sight_on (PREVIEW GAMECORE 0x40164c70)
// UPGRADED: mods -- is_doing_nico_sight_on is hookable
std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr) {
    AOM_MOD_HOOK(is_doing_nico_sight_on, sightPtr);
    const std::uint32_t v = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(sightPtr));
    return (v != 0) ? 1 : 0;
}

}  // extern "C"

namespace gamecore {
namespace player_motioncol_leaves_re {
namespace plh {}
}
}  // namespace gamecore::player_motioncol_leaves_re::plh

// ===========================================================================
// gamecore::-NAMESPACED reroutes (C++-mangled demands).
// ===========================================================================
namespace gamecore {}  // namespace gamecore

#endif  // AOM_PLAYER_REROUTE_SHIMS_RE_H
