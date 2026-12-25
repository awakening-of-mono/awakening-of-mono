#pragma once
#include "cameraman_struct.h"
#include "camera_decls.h"

namespace gamecore {

// Camera struct offsets (verified from decompilation)
namespace CameraOffsets {
constexpr int GAME_CAMERA = 0x20;             // get_game_camera: cameraman + 0x20
constexpr int CAM_PARAM_MGR = 0x50;           // is_reset_or_lws_movie_or_cutout: cam + 0x50
constexpr int PREV_TARGET = 0x84;             // CAM_doit_target: cameraman + 0x84
constexpr int INTERP_PARAM_MGR = 0xcb8;       // get_interp_game_camera_param: cam + 0xcb8 (retail)
constexpr int CAM_STATE = 0x1360;             // get_game_camera_cur_mode: cam + 0x1360 (retail, init -1)
constexpr int CAM_STATE_NEXT = 0x1364;        // constructor: init -1 (sentinel, retail)
constexpr int CAM_MODE_LOCAL_PARAM = 0x1370;  // get_game_camera_mode_local_parameter (retail)
constexpr int CUR_CAMERA_TARGET = 0x1c;       // get_cur_camera_target: cameraman + 0x1c
constexpr int POST_BOSS_FLAG = 0x18;          // set_post_boss_dead: gamecam + 0x18
constexpr int INTEREST_FLAG = 0x3120;         // begin_object_interest: gamecam + 0x3120
constexpr int LWS_MOVIE_FLAG = 0x3574;        // end_stream_lws_movie: cleared to 0 (retail)
constexpr int PAUSE_RISE_WORK = 0x3750;       // request_end_pause_rise: cam + 0x3750 (retail)
constexpr int WV_MATRIX = 0x37d0;             // get_game_camera_WV_matrix: gamecam + 0x37d0 (retail)
}

// Cameraman manager (from init/create/employ/change decompilation)
namespace CameramanManager {
constexpr int MAX_CAMERAMEN = 4;        // 4 cameraman slots
constexpr int CAMERAMAN_SIZE = 0x3820;  // bytes per cameraman (16-byte aligned)
}

// Camera base space types (from CAM_get_parent_obj_by_base_space)
namespace CameraBaseSpace {
constexpr int PLAYER = 1;        // default (returns null)
constexpr int CAM_TARGET = 2;    // get_cur_camera_target
constexpr int BOSS = 3;          // GAMEUTIL_get_boss_obj
constexpr int BOSS_CLOUD = 4;    // getBossCloudObj
constexpr int CAM_TARGET_2 = 8;  // same as CAM_TARGET
}

// Camera mode values (from get_game_camera_cur_mode / is_reset_or_lws_movie)
namespace CameraMode {
constexpr int RESET = 0;      // camera in reset state
constexpr int LWS_MOVIE = 8;  // camera playing LWS movie
// is_reset_or_lws_movie returns true for mode 0 or 8
}

// Camera param mode entry stride (from is_already_set decompilation)
constexpr int CAMERA_MODE_ENTRY_STRIDE = 0x65c;  // bytes per camera mode parameter set (retail)

// Camera param manager offsets (from get_interp_time/ratio)
namespace CameraParamMgr {
constexpr int PARAM_TYPE = 0x04;       // from get_interp_ratio: paramMgr + 0x04
constexpr int INTERP_TIME = 0x20;      // from get_interp_time: if < 0, use fallback
constexpr int FALLBACK_RATIO = 0x688;  // from get_interp_ratio: if time < 0
constexpr int FALLBACK_TIME = 0x68c;   // from get_interp_time: if time < 0
}

// Exact port of GAMEUTIL_set_game_camera_free_mode_reverse_cntrlLR (PREVIEW GAMECORE 0x40108498).
// UPGRADED: mods -- GAMEUTIL_set_game_camera_free_mode_reverse_cntrlLR is hookable
inline void GAMEUTIL_set_game_camera_free_mode_reverse_cntrlLR(std::int32_t value) {
    AOM_MOD_HOOK(GAMEUTIL_set_game_camera_free_mode_reverse_cntrlLR, value);
    freeCameraReverseCntrlLR() = value;
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_int (PREVIEW GAMECORE 0x401084A8).
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_int is hookable
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_int);
    return freeCameraReverseCntrlLR();
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool (PREVIEW GAMECORE 0x401084B8).
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool is hookable
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool);
    return freeCameraReverseCntrlLR() != 0 ? 1 : 0;
}

// Exact port of GAMEUTIL_set_game_camera_free_mode_reverse_cntrlUD (PREVIEW GAMECORE 0x401084C8).
// UPGRADED: mods -- GAMEUTIL_set_game_camera_free_mode_reverse_cntrlUD is hookable
inline void GAMEUTIL_set_game_camera_free_mode_reverse_cntrlUD(std::int32_t value) {
    AOM_MOD_HOOK(GAMEUTIL_set_game_camera_free_mode_reverse_cntrlUD, value);
    freeCameraReverseCntrlUD() = value;
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_int (PREVIEW GAMECORE 0x401084D8).
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_int is hookable
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_int);
    return freeCameraReverseCntrlUD();
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool (PREVIEW GAMECORE 0x401084E8).
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool is hookable
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool);
    return freeCameraReverseCntrlUD() != 0 ? 1 : 0;
}

// Exact port of GAMEUTIL_set_game_camera_free_mode_angle_vel_ratio (PREVIEW GAMECORE 0x401084F8).
// UPGRADED: mods -- GAMEUTIL_set_game_camera_free_mode_angle_vel_ratio is hookable
inline void GAMEUTIL_set_game_camera_free_mode_angle_vel_ratio(std::int32_t setting) {
    AOM_MOD_HOOK(GAMEUTIL_set_game_camera_free_mode_angle_vel_ratio, setting);
    freeCameraAngleVelRatio() = setting;
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_int (PREVIEW GAMECORE 0x40108508).
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_int is hookable
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_int);
    return freeCameraAngleVelRatio();
}

// Exact port of begin_object_interest_game_camera (RETAIL GAMECORE 0x401EBCB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDC60 -- game-camera word +0x3120 -> +0x3114
// UPGRADED: mods -- begin_object_interest_game_camera is hookable
inline void begin_object_interest_game_camera(void* gameCamera) {
    AOM_MOD_HOOK(begin_object_interest_game_camera, gameCamera);
    static_cast<::gamecore::GameCamera*>(gameCamera)->ctrl2FF0.objectInterestBegun = 1;
}

// Exact port of end_object_interest_game_camera (PREVIEW GAMECORE 0x401CDC70).
inline void end_object_interest_game_camera([[maybe_unused]] void* gameCamera) {
    // 0x401CDC70: `jr ra` / `nop` — the binary's body is empty.
}

}  // namespace gamecore
