#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"

#include "cameraman_manager.h"

#include "cam.h"

#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
int bossStatGetActiveBoss();  // boss/boss_state.h
namespace player_input_leaves_re {
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit);
std::uintptr_t GetPlayerControlButtonContext();
}  // namespace player_input_leaves_re
}  // namespace gamecore

inline int32_t get_cur_base_mode_condition_game_camera_param_manager(const char* paramMgr);
inline int32_t get_cur_base_mode_manager_game_camera_param_manager(const char* paramMgr);
inline char* get_interp_game_camera_param_game_camera_param_manager(char* paramMgr);
inline int32_t act_camera_cutout_game_camera_param_manager(int32_t paramMgr, int32_t gameCam);

namespace gamecore {
inline void constructFixedPointLwsCameraCntrl(std::uint32_t* lwsCntrl);
inline void constructMainLwsCameraCntrl(std::uint32_t* lwsCntrl);
inline void aom_coopEndLwsChain(std::uint32_t slot);  // link/bridges/coop_view.h
}  // namespace gamecore

inline int32_t get_boss_subjective_camera_lws_animation_param();

// Exact port of constructor_game_camera (RETAIL GAMECORE 0x401E5618)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C6D68 -- retail game camera layout (control block +0x1370, sub-controllers 0x10 lower)
// UPGRADED: mods -- constructor_game_camera is hookable
inline void constructor_game_camera(int32_t* gameCam, void* scriptCtx) {
    AOM_MOD_HOOK(constructor_game_camera, gameCam, scriptCtx);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    gc->jackState = ::gamecore::kGameCameraJackNone;
    gc->standbyOk = 0;

    ::gamecore::constructor_camera_etc_condition(reinterpret_cast<int32_t*>(&gc->etcCondition));
    ::gamecore::constructor_game_camera_param_manager(reinterpret_cast<int32_t*>(&gc->paramManager));

    gc->prevMode = -1;
    gc->curMode = -1;

    // kernel::Partition is int32_t, so the script context crosses as a 4-byte PS2 handle.
    ::gamecore::constructor_game_camera_cntrl_block(
        &gc->controlBlock, static_cast<::kernel::Partition>(reinterpret_cast<uintptr_t>(scriptCtx)));

    ::gamecore::clearGameCameraPtr(&gc->resetCountdown);
    ::gamecore::resetCameraControlSections(&gc->ctrl2C44, 1);
    ::gamecore::initCameraAimControlSmall(reinterpret_cast<uint32_t*>(&gc->ctrl2D20));
    ::gamecore::initAimControlWithSpring(reinterpret_cast<uint32_t*>(&gc->ctrl2DE0));
    ::gamecore::initCameraAimControl(reinterpret_cast<uint32_t*>(&gc->ctrl2ED0));
    ::gamecore::initCameraAimControlStruct(reinterpret_cast<uint32_t*>(&gc->ctrl2FF0), 1);
    ::gamecore::initYawPitchCntrl(reinterpret_cast<int32_t*>(&gc->ctrl3120));
    ::gamecore::constructFixedPointLwsCameraCntrl(reinterpret_cast<uint32_t*>(&gc->lwsFixedPoint));
    ::gamecore::constructMainLwsCameraCntrl(reinterpret_cast<uint32_t*>(&gc->lwsMovie));
    ::gamecore::constructor_camera_pause_rise(reinterpret_cast<int32_t*>(gc->pauseRise));

    char* const interp =
        get_interp_game_camera_param_game_camera_param_manager(reinterpret_cast<char*>(&gc->paramManager));

    // Tail call, a0 = gameCam (unchanged), a1 = v0.
    ::gamecore::linkGameCameraSubControllers(static_cast<int32_t>(reinterpret_cast<uintptr_t>(gameCam)),
                                             static_cast<int32_t>(reinterpret_cast<uintptr_t>(interp)));
}

// Exact port of constructor_mode_common_camera_data (PREVIEW GAMECORE 0x401CD838)
// UPGRADED: mods -- constructor_mode_common_camera_data is hookable
inline void constructor_mode_common_camera_data(int32_t* camData) {
    AOM_MOD_HOOK(constructor_mode_common_camera_data, camData);
    // Words 0-3: ZeroPoint (0,0,0,1) -- reloc NAME at 0x401cd838/840
    *reinterpret_cast<float*>(&camData[0]) = 0.0f;
    *reinterpret_cast<float*>(&camData[1]) = 0.0f;
    *reinterpret_cast<float*>(&camData[2]) = 0.0f;
    *reinterpret_cast<float*>(&camData[3]) = 1.0f;

    // Words 4-7: ZeroPoint (0,0,0,1) -- same cell, second lq
    *reinterpret_cast<float*>(&camData[4]) = 0.0f;
    *reinterpret_cast<float*>(&camData[5]) = 0.0f;
    *reinterpret_cast<float*>(&camData[6]) = 0.0f;
    *reinterpret_cast<float*>(&camData[7]) = 1.0f;

    // Words 8-11: ZUnitVector (0,0,1,0) -- reloc NAME at 0x401cd83c/844
    *reinterpret_cast<float*>(&camData[8]) = 0.0f;
    *reinterpret_cast<float*>(&camData[9]) = 0.0f;
    *reinterpret_cast<float*>(&camData[10]) = 1.0f;
    *reinterpret_cast<float*>(&camData[11]) = 0.0f;

    camData[12] = 0;                                 // yaw
    camData[13] = 0;                                 // pitch
    *reinterpret_cast<float*>(&camData[14]) = 4.5f;  // distance (0x40900000)
}

// Exact port of copy_mode_common_camera_data (PREVIEW GAMECORE 0x401CD880):
// UPGRADED: mods -- copy_mode_common_camera_data is hookable
inline void copy_mode_common_camera_data(int32_t* dst, const int32_t* src) {
    AOM_MOD_HOOK(copy_mode_common_camera_data, dst, src);
    // Copy 4 vec4s (16 words) + 3 floats = effectively 15 words from decompilation
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[4] = src[4];
    dst[5] = src[5];
    dst[6] = src[6];
    dst[7] = src[7];
    dst[8] = src[8];
    dst[9] = src[9];
    dst[10] = src[10];
    dst[11] = src[11];
    dst[12] = src[12];  // yaw
    dst[13] = src[13];  // pitch
    dst[14] = src[14];  // distance
}

// Exact port of update_by_yaw_pitch_mode_common_camera_data (PREVIEW GAMECORE 0x401CD8B8)
// UPGRADED: mods -- update_by_yaw_pitch_mode_common_camera_data is hookable
// The look-at stays; the eye is moved (0x401CD8E0 a0 = data+0x00 out, 0x401CD8F0 a2 = data+0x10).
inline void update_by_yaw_pitch_mode_common_camera_data(::gamecore::CameraData* commonData) {
    AOM_MOD_HOOK(update_by_yaw_pitch_mode_common_camera_data, commonData);
    float* const dir = commonData->direction;
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(  // 0x401CD8D8
        reinterpret_cast<vu0::vec4f*>(dir), commonData->yaw, commonData->pitch);
    ::gamecore::CAM_get_camera_position_by_look_at(  // 0x401CD8FC (tail)
        commonData->distance, commonData->position, dir, commonData->lookAt);
}

// Exact port of initCameraControlSubsystems (RETAIL GAMECORE 0x401EC778)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE718 -- CAM target +0x23C; collision finders +0x1800/+0x1814
// UPGRADED: mods -- initCameraControlSubsystems is hookable
inline void initCameraControlSubsystems(::gamecore::CameraControlBlock* cameraWork) {
    AOM_MOD_HOOK(initCameraControlSubsystems, cameraWork);
    ::gamecore::CAM_destructor_target(&cameraWork->camTarget);
    ::manager::ReleaseCollisionFinder(reinterpret_cast<int*>(cameraWork->collisionFinder1800));
    ::manager::ReleaseCollisionFinder(reinterpret_cast<int*>(cameraWork->collisionFinder1814));
}

// Exact port of flush_game_camera (RETAIL GAMECORE 0x401EB9B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CD990 -- the control block is gameCam+0x1370
// UPGRADED: mods -- flush_game_camera is hookable
inline void flush_game_camera(char* gameCam) {
    AOM_MOD_HOOK(flush_game_camera, gameCam);
    initCameraControlSubsystems(&reinterpret_cast<::gamecore::GameCamera*>(gameCam)->controlBlock);
}

// Exact port of reset_game_camera (RETAIL GAMECORE 0x401EBA88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDA48 -- the reset counter is gameCam+0x2C40
// UPGRADED: mods -- reset_game_camera is hookable
inline void reset_game_camera(char* gameCam) {
    AOM_MOD_HOOK(reset_game_camera, gameCam);
    reinterpret_cast<::gamecore::GameCamera*>(gameCam)->resetCountdown = 5;
}

// Exact port of get_game_camera_cur_mode (RETAIL GAMECORE 0x401EBA98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDA58 -- the current mode is gameCam+0x1360
// UPGRADED: mods -- get_game_camera_cur_mode is hookable
inline int32_t get_game_camera_cur_mode(const char* gameCam) {
    AOM_MOD_HOOK(get_game_camera_cur_mode, gameCam);
    return reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode;
}

// Exact port of is_reset_or_lws_movie_game_camera (RETAIL GAMECORE 0x401EBAA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDA60 -- the current mode is gameCam+0x1360
// UPGRADED: mods -- is_reset_or_lws_movie_game_camera is hookable
inline int32_t is_reset_or_lws_movie_game_camera(const char* gameCam) {
    AOM_MOD_HOOK(is_reset_or_lws_movie_game_camera, gameCam);
    int32_t mode = reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode;
    if (mode == ::gamecore::kGameCameraModeReset || mode == ::gamecore::kGameCameraModeLwsMovie) {
        return 1;
    }
    return 0;
}

// Exact port of is_reset_or_lws_movie_or_cutout_game_camera (RETAIL GAMECORE 0x401EBAC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDA80 -- the current mode is gameCam+0x1360
// UPGRADED: mods -- is_reset_or_lws_movie_or_cutout_game_camera is hookable
inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam) {
    AOM_MOD_HOOK(is_reset_or_lws_movie_or_cutout_game_camera, gameCam);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    int32_t mode = gc->curMode;
    if (mode == ::gamecore::kGameCameraModeReset || mode == ::gamecore::kGameCameraModeLwsMovie) {
        return 1;
    }
    // `bnel v0,s0` is branch-likely: v0 = 0 only when the callee did not return 1.
    int32_t cutoutActive =
        act_camera_cutout_game_camera_param_manager(static_cast<int32_t>(reinterpret_cast<intptr_t>(&gc->paramManager)),
                                                    static_cast<int32_t>(reinterpret_cast<intptr_t>(gameCam)));
    if (cutoutActive != 1) {
        return 0;
    }
    return 1;
}

// Exact port of is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera (RETAIL GAMECORE 0x401EBB20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDAE0 -- the current mode is gameCam+0x1360
// UPGRADED: mods -- is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera is hookable
inline int32_t is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera(char* gameCam) {
    AOM_MOD_HOOK(is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera, gameCam);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    int32_t mode = gc->curMode;
    bool result = (mode == ::gamecore::kGameCameraModeReset) || (mode == ::gamecore::kGameCameraModeLwsMovie);
    if (!result) {
        int32_t paramMgr = static_cast<int32_t>(reinterpret_cast<intptr_t>(&gc->paramManager));
        result = act_camera_cutout_game_camera_param_manager(
                     paramMgr, static_cast<int32_t>(reinterpret_cast<intptr_t>(gameCam))) == 1;
    }
    // The mode is re-read after the cutout call.
    if (!result && gc->curMode == ::gamecore::kGameCameraModeLwsFixedPoint) {
        return 1;
    }
    return result ? 1 : 0;
}

// Exact port of get_cur_using_lws_anime_mode_base_class (RETAIL GAMECORE 0x401EBBA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDB68 -- retail mode and mode-work offsets
// UPGRADED: mods -- get_cur_using_lws_anime_mode_base_class is hookable
inline int get_cur_using_lws_anime_mode_base_class(int gameCamAddr) {
    AOM_MOD_HOOK(get_cur_using_lws_anime_mode_base_class, gameCamAddr);
    ::gamecore::GameCamera* const gc =
        ::kernel::ps2mem::ps2ptr<::gamecore::GameCamera>(static_cast<std::uint32_t>(gameCamAddr));
    int result = static_cast<int>(reinterpret_cast<intptr_t>(&gc->lwsFixedPoint));
    if ((gc->curMode != ::gamecore::kGameCameraModeLwsFixedPoint) &&
        (result = 0, gc->curMode == ::gamecore::kGameCameraModeLwsMovie)) {
        result = static_cast<int>(reinterpret_cast<intptr_t>(&gc->lwsMovie));
    }
    return result;
}

// Exact port of jack_game_camera (PREVIEW GAMECORE 0x401CDBA8):
// UPGRADED: mods -- jack_game_camera is hookable
inline void jack_game_camera(int32_t* gameCam) {
    AOM_MOD_HOOK(jack_game_camera, gameCam);
    reinterpret_cast<::gamecore::GameCamera*>(gameCam)->jackState = ::gamecore::kGameCameraJacked;
}

// Exact port of end_jack_game_camera (PREVIEW GAMECORE 0x401CDBB8)
// UPGRADED: mods -- end_jack_game_camera is hookable
inline void end_jack_game_camera(int32_t* jackWork) {
    AOM_MOD_HOOK(end_jack_game_camera, jackWork);
    reinterpret_cast<::gamecore::GameCamera*>(jackWork)->jackState = ::gamecore::kGameCameraJackNone;  // sw zero,0(a0)
    reset_game_camera(reinterpret_cast<char*>(jackWork));  // j 0x401cda48 (a0 unchanged)
}

// Exact port of begin_pause_rise_game_camera (RETAIL GAMECORE 0x401EBC10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDBD0 -- pause rise at gameCam+0x3750
// UPGRADED: mods -- begin_pause_rise_game_camera is hookable
inline void begin_pause_rise_game_camera(int32_t* gameCam, int32_t* param2) {
    AOM_MOD_HOOK(begin_pause_rise_game_camera, gameCam, param2);
    if (reinterpret_cast<::gamecore::GameCamera*>(gameCam)->jackState != ::gamecore::kGameCameraJackPauseRise) {
        reinterpret_cast<::gamecore::GameCamera*>(gameCam)->jackState = ::gamecore::kGameCameraJackPauseRise;
        init_camera_pause_rise(
            reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::GameCamera*>(gameCam)->pauseRise), gameCam);
    }
}

// Exact port of request_end_pause_rise_game_camera (RETAIL GAMECORE 0x401EBC58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDC18 -- pause rise at gameCam+0x3750
// UPGRADED: mods -- request_end_pause_rise_game_camera is hookable
inline void request_end_pause_rise_game_camera(char* gameCam) {
    AOM_MOD_HOOK(request_end_pause_rise_game_camera, gameCam);
    request_end_camera_pause_rise(
        reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::GameCamera*>(gameCam)->pauseRise));
}

// Exact port of is_end_pause_rise_game_camera (RETAIL GAMECORE 0x401EBC78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDC38 -- pause rise at gameCam+0x3750
// UPGRADED: mods -- is_end_pause_rise_game_camera is hookable
inline bool is_end_pause_rise_game_camera(const char* gameCam) {
    AOM_MOD_HOOK(is_end_pause_rise_game_camera, gameCam);
    return is_end_camera_pause_rise(
        reinterpret_cast<const int32_t*>(reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->pauseRise));
}

// Exact port of is_game_camera_standby_ok (PREVIEW GAMECORE 0x401CDC50):
// UPGRADED: mods -- is_game_camera_standby_ok is hookable
inline int32_t is_game_camera_standby_ok(const char* gameCam) {
    AOM_MOD_HOOK(is_game_camera_standby_ok, gameCam);
    return reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->standbyOk;
}

// Exact port of reset_game_camera_standby_flag (PREVIEW GAMECORE 0x401CDC58):
// UPGRADED: mods -- reset_game_camera_standby_flag is hookable
inline void reset_game_camera_standby_flag(char* gameCam) {
    AOM_MOD_HOOK(reset_game_camera_standby_flag, gameCam);
    reinterpret_cast<::gamecore::GameCamera*>(gameCam)->standbyOk = 0;
}

uint32_t get_camera_obj(void* obj);  // GAMECORE 0x401C5298, camera/get_camera_obj.h:9
namespace manager {
uint8_t* get_camera_position(uint8_t* cameraObj);  // MANAGER 0x402DBA38, manager/camera/camera_context.h:221
void* get_main_type_camera_lws_animation();        // MANAGER 0x402DAE60, spelled as at the manager
                                                   // block further down this file
}

// Exact port of is_playing_lws_movie_now_game_camera (RETAIL GAMECORE 0x401EBD20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDCB0 -- no camera-position read before the LWS lookup
// UPGRADED: mods -- is_playing_lws_movie_now_game_camera is hookable
inline int32_t is_playing_lws_movie_now_game_camera(void* cameraman) {
    AOM_MOD_HOOK(is_playing_lws_movie_now_game_camera, cameraman);
    ::gamecore::GameCamera* const gameCam = static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman));
    if (gameCam->curMode == ::gamecore::kGameCameraModeLwsMovie) {
        return 1;
    }
    return (::manager::get_main_type_camera_lws_animation() != nullptr) ? 1 : 0;
}

// Exact port of get_look_lws_anime_camera_flag (PREVIEW GAMECORE 0x401CDD08):
// UPGRADED: mods -- get_look_lws_anime_camera_flag is hookable
inline int32_t* get_look_lws_anime_camera_flag() {
    AOM_MOD_HOOK(get_look_lws_anime_camera_flag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::lookLwsAnimeCameraFlag));
}

// Exact port of get_cur_using_camera_mode_condition_param_game_camera (PREVIEW GAMECORE 0x401CDD18):
// UPGRADED: mods -- get_cur_using_camera_mode_condition_param_game_camera is hookable
inline int32_t get_cur_using_camera_mode_condition_param_game_camera(const char* gameCam) {
    AOM_MOD_HOOK(get_cur_using_camera_mode_condition_param_game_camera, gameCam);
    return get_cur_base_mode_condition_game_camera_param_manager(
        reinterpret_cast<const char*>(&reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->paramManager));
}

// Exact port of get_cur_using_camera_mode_manager_param_game_camera (PREVIEW GAMECORE 0x401CDD30):
// UPGRADED: mods -- get_cur_using_camera_mode_manager_param_game_camera is hookable
inline int32_t get_cur_using_camera_mode_manager_param_game_camera(const char* gameCam) {
    AOM_MOD_HOOK(get_cur_using_camera_mode_manager_param_game_camera, gameCam);
    return get_cur_base_mode_manager_game_camera_param_manager(
        reinterpret_cast<const char*>(&reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->paramManager));
}

// Exact port of begin_check_and_boot_boss_subjective_camera_lws_animation (PREVIEW GAMECORE 0x401CDEB0):
// UPGRADED: mods -- begin_check_and_boot_boss_subjective_camera_lws_animation is hookable
inline void begin_check_and_boot_boss_subjective_camera_lws_animation() {
    AOM_MOD_HOOK(begin_check_and_boot_boss_subjective_camera_lws_animation);
    // Empty function — exact match of decompilation
    return;
}

namespace manager {
void* get_main_type_camera_lws_animation();
int32_t get_camera_lws_animation_param(uint8_t* param);
int32_t sePlaySystemSound(int32_t soundId);  // real body: manager/audio/se_bd_file.h:723
}

// Exact port of check_and_boot_boss_subjective_camera_lws_animation (RETAIL GAMECORE 0x401E5308)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C6BC0 -- a two-button pad chord; SNAKE_C and NARGA gate on the boss height
// UPGRADED: mods -- check_and_boot_boss_subjective_camera_lws_animation is hookable
inline void check_and_boot_boss_subjective_camera_lws_animation(float innerRadius, float outerRadius) {
    AOM_MOD_HOOK(check_and_boot_boss_subjective_camera_lws_animation, innerRadius, outerRadius);
    uintptr_t playerObj = static_cast<uintptr_t>(::gamecore::GAMEUTIL_get_player_obj());
    uintptr_t bossObj = static_cast<uintptr_t>(::gamecore::GAMEUTIL_get_boss_obj());
    int32_t lwsParam = get_boss_subjective_camera_lws_animation_param();

    if (playerObj == 0 || bossObj == 0 || lwsParam == 0)
        return;

    uintptr_t cameraLwsType = reinterpret_cast<uintptr_t>(::manager::get_main_type_camera_lws_animation());

    ::manager::LayoutClass* playerLC =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    ::manager::LayoutClass* bossLC =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossObj)));
    const float* playerPos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(playerLC->posPtr.addr));
    const float* bossPos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(bossLC->posPtr.addr));
    // vmul.xz then vaddbc.x.z: the planar distance squared.
    const float dx = playerPos[0] - bossPos[0];
    const float dz = playerPos[2] - bossPos[2];
    const float distSq = dx * dx + dz * dz;

    // Both buttons of a chord (bit numbers at gcGlobalVar+0x330 / +0x338), one held and one pressed.
    const ::manager::PadManagerChannel* const pad = ::manager::padManagerData();
    const uint32_t held = pad->state.held;
    const uint32_t pressed = pad->state.pressed;
    const uint32_t bitA = 1u << *reinterpret_cast<const uint32_t*>(&gcGlobal()->playerControlButtonContext[7]);
    const uint32_t bitB = 1u << *reinterpret_cast<const uint32_t*>(&gcGlobal()->playerControlButtonContext[9]);
    const bool chord = ((held & bitA) != 0 && (pressed & bitB) != 0) || ((pressed & bitA) != 0 && (held & bitB) != 0);

    // The SNAKE_C boss below y -37.5 and the NARGA boss below y -13.5 do not take the camera.
    auto bossHeightAllows = [bossObj]() -> bool {
        const int32_t activeBoss = ::gamecore::bossStatGetActiveBoss();
        float limit;
        if (activeBoss == static_cast<int32_t>(
                              ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("BossStatus_SNAKE_C")))) {
            limit = -37.5f;  // 0xC2160000
        } else if (activeBoss == static_cast<int32_t>(::kernel::xff_import::rd32(
                                     ::kernel::xff_import::resolveImport("BossStatus_NARGA")))) {
            limit = -13.5f;  // 0xC1580000
        } else {
            return true;
        }
        ::manager::LayoutClass* lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossObj)));
        const float* pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));
        return !(pos[1] < limit);
    };

    if (cameraLwsType != 0 &&
        lwsParam == ::manager::get_camera_lws_animation_param(reinterpret_cast<uint8_t*>(cameraLwsType))) {
        if (chord || outerRadius * outerRadius < distSq || !bossHeightAllows()) {
            ::manager::end_camera_lws_animation_by_paramID(lwsParam);
        }
        return;
    }

    if (!chord)
        return;

    if (distSq < innerRadius * innerRadius && bossHeightAllows()) {
        ::manager::boot_camera_lws_animation_by_script(lwsParam);
        return;
    }

    ::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_beep_test"))));
}

// Exact port of end_check_and_boot_boss_subjective_camera_lws_animation (PREVIEW GAMECORE 0x401CDEB8):
// UPGRADED: mods -- end_check_and_boot_boss_subjective_camera_lws_animation is hookable
//   If boss has subjective camera LWS animation param, calls end_camera_lws_animation.
inline void end_check_and_boot_boss_subjective_camera_lws_animation() {
    AOM_MOD_HOOK(end_check_and_boot_boss_subjective_camera_lws_animation);
    // Get boss subjective camera LWS animation param (0x401ce258)
    int32_t param = get_boss_subjective_camera_lws_animation_param();

    if (param == 0) {
        return;
    }

    // Tail call, reloc @0x401cdeb8's `j` -> end_camera_lws_animation_by_paramID (MANAGER import).
    ::manager::end_camera_lws_animation_by_paramID(param);
}

// Exact port of end_stream_lws_movie_playing_game_camera (PREVIEW GAMECORE 0x401CDF00)

// Exact port of compel_end_lws_movie_mode_game_camera (RETAIL GAMECORE 0x401EBF60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDF08 -- retail mode work; no camera-position read before the LWS lookup
// UPGRADED: coop -- the other player's cameraman drops the next cut too
// UPGRADED: mods -- compel_end_lws_movie_mode_game_camera is hookable
inline int32_t compel_end_lws_movie_mode_game_camera(void* cameraman) {
    AOM_MOD_HOOK(compel_end_lws_movie_mode_game_camera, cameraman);
    ::gamecore::LwsAnimeModeBase* const modeWork =
        &static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman))->lwsMovie;
    ::gamecore::GameCamera* const gameCam = static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman));

    bool shouldEnd;
    if (gameCam->curMode == ::gamecore::kGameCameraModeLwsMovie) {
        shouldEnd = true;
    } else {
        shouldEnd = ::manager::get_main_type_camera_lws_animation() != nullptr;
    }
    if (!shouldEnd) {
        return 0;
    }

    const int32_t lwsHandle = static_cast<int32_t>(modeWork->lwsAnimation.addr);
    if (lwsHandle != 0) {
        const int32_t lwsParam =
            ::manager::get_camera_lws_animation_param(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(lwsHandle)));
        ::manager::end_camera_lws_animation_by_paramID(lwsParam);
        modeWork->bootByScript = 0;
        ::gamecore::aom_coopEndLwsChain(static_cast<std::uint32_t>(lwsHandle));
    }
    return 1;
}

// Exact port of get_boss_interest_position_game_camera (RETAIL GAMECORE 0x401EBFE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDFA8 -- retail mode and sub-controller offsets
// UPGRADED: mods -- get_boss_interest_position_game_camera is hookable
inline int32_t get_boss_interest_position_game_camera(float* posOut, const char* gameCam) {
    AOM_MOD_HOOK(get_boss_interest_position_game_camera, posOut, gameCam);
    const ::gamecore::GameCamera* const gc = reinterpret_cast<const ::gamecore::GameCamera*>(gameCam);
    int32_t mode = gc->curMode;
    int32_t flag = gc->ctrl2ED0.targetAcquired;
    if (mode == ::gamecore::kGameCameraModeBossInterest && flag == 1) {
        std::memcpy(posOut, gc->ctrl2ED0.interestPos, 16);
        return 1;
    }
    return 0;
}

// Exact port of get_object_interest_position_game_camera (RETAIL GAMECORE 0x401EC020)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDFE0 -- retail mode and sub-controller offsets
// UPGRADED: mods -- get_object_interest_position_game_camera is hookable
inline int32_t get_object_interest_position_game_camera(float* posOut, const char* gameCam) {
    AOM_MOD_HOOK(get_object_interest_position_game_camera, posOut, gameCam);
    const ::gamecore::GameCamera* const gc = reinterpret_cast<const ::gamecore::GameCamera*>(gameCam);
    int32_t mode = gc->curMode;
    int32_t flag = gc->ctrl2FF0.targetAcquired;
    if (mode == ::gamecore::kGameCameraModeObjectInterest && flag == 1) {
        std::memcpy(posOut, gc->ctrl2FF0.interestPos, 16);
        return 1;
    }
    return 0;
}

namespace gamecore {
int32_t CheckSwordIndicateAimPoint(std::uint32_t obj);
}  // 0x401AF150

inline std::int32_t isCameraTimerPositive(::gamecore::CameraControlBlock* obj);
// Exact port of is_boss_interest_mode_game_camera (RETAIL GAMECORE 0x401EC058)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE018 -- a1 is the game camera; the button gate reads the gameCam+0x3110 pair
// UPGRADED: mods -- is_boss_interest_mode_game_camera is hookable
inline int32_t is_boss_interest_mode_game_camera(int32_t nextMode, char* gameCam) {
    AOM_MOD_HOOK(is_boss_interest_mode_game_camera, nextMode, gameCam);
    using ::gamecore::player_input_leaves_re::GAMEUTIL_is_push_or_down_1p_button;

    ::gamecore::CameraControlBlock* const camSub = &reinterpret_cast<::gamecore::GameCamera*>(gameCam)->controlBlock;
    if (camSub->interestAllowed != 1)
        return 0;
    if (isCameraTimerPositive(camSub) != 0)
        return 0;
    if (bossInterestButtonLatch() != 0)
        return 0;

    bool pressed;
    if (GAMEUTIL_is_push_or_down_1p_button(0, bossInterestKey()) == 1) {
        pressed = true;
    } else if (*reinterpret_cast<const uint64_t*>(
                   &reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->ctrl2FF0.objectInterestTarget) !=
               0x0000000100000001ULL) {
        pressed = false;
    } else {
        const std::uintptr_t ctx = ::gamecore::player_input_leaves_re::GetPlayerControlButtonContext();
        pressed = GAMEUTIL_is_push_or_down_1p_button(
                      0, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(ctx))[5]) == 1;
    }
    if (!pressed)
        return 0;

    if (nextMode == ::gamecore::kGameCameraModeBossInterest)
        return 1;
    uint8_t interestPos[64];
    if (::gamecore::GAMEUTIL_get_boss_interest_position(interestPos, 0) == 1)
        return 1;
    return (::gamecore::CheckSwordIndicateAimPoint(
                static_cast<uint32_t>(CAM_get_target_obj(reinterpret_cast<const int32_t*>(&camSub->camTarget)))) > 0)
               ? 1
               : 0;
}

// Exact port of is_mode_change_game_camera (RETAIL GAMECORE 0x401EC160)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE0D8 -- retail current / previous mode cells
// UPGRADED: mods -- is_mode_change_game_camera is hookable
inline bool is_mode_change_game_camera(void* cameraman) {
    AOM_MOD_HOOK(is_mode_change_game_camera, cameraman);
    extern void* get_game_camera(void*);
    const ::gamecore::GameCamera* const gameCam =
        static_cast<const ::gamecore::GameCamera*>(get_game_camera(cameraman));
    int32_t prevMode = gameCam->prevMode;
    int32_t curMode = gameCam->curMode;
    return curMode != prevMode;
}

// Exact port of is_view_angle_exist_lws_anime_mode_base (PREVIEW GAMECORE 0x401CE138):
// UPGRADED: mods -- is_view_angle_exist_lws_anime_mode_base is hookable
inline bool is_view_angle_exist_lws_anime_mode_base(int modeBaseAddr) {
    AOM_MOD_HOOK(is_view_angle_exist_lws_anime_mode_base, modeBaseAddr);
    return 0.0f < ::kernel::ps2mem::ps2ptr<const ::gamecore::LwsAnimeModeBase>(static_cast<std::uint32_t>(modeBaseAddr))
                      ->lwsBaseData.viewAngle;
}

// Exact port of get_view_angle_lws_anime_mode_base (PREVIEW GAMECORE 0x401CE158):
// UPGRADED: mods -- get_view_angle_lws_anime_mode_base is hookable
inline float get_view_angle_lws_anime_mode_base(int modeBaseAddr) {
    AOM_MOD_HOOK(get_view_angle_lws_anime_mode_base, modeBaseAddr);
    const ::gamecore::LwsAnimeModeBase* const modeWork =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::LwsAnimeModeBase>(static_cast<std::uint32_t>(modeBaseAddr));
    float result = -1.0f;
    if (0.0f < modeWork->lwsBaseData.viewAngle) {
        result = modeWork->curBaseData.viewAngle;
    }
    return result;
}

// Exact port of add_camera_mode_common_param_segment (RETAIL GAMECORE 0x401EC218)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE190 -- 0x194-byte records; self-references at +0x14/+0x98/+0xA4
// UPGRADED: mods -- add_camera_mode_common_param_segment is hookable
inline void add_camera_mode_common_param_segment(void* segment) {
    AOM_MOD_HOOK(add_camera_mode_common_param_segment, segment);
    if (segment == nullptr)
        return;

    char* segPtr = static_cast<char*>(segment);
    int32_t count = static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(segPtr)->count);
    int32_t dataPtr = static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(segPtr)->dataAdrs);

    for (int i = 0; i < count; i++) {
        const int32_t entry = dataPtr + i * static_cast<int32_t>(sizeof(::gamecore::SCameraModeCommonParam));
        ::gamecore::SCameraModeCommonParam* const e =
            ::kernel::ps2mem::ps2ptr<::gamecore::SCameraModeCommonParam>(static_cast<std::uint32_t>(entry));
        e->lwsAnimRefSlot = entry + 0x10;
        e->baseDirectionNodeRef = entry + 0x94;
        e->baseDirectionNodeRef2 = entry + 0xa0;
    }
}

// Exact port of add_camera_mode_manager_segment (PREVIEW GAMECORE 0x401CE1E0):
// UPGRADED: mods -- add_camera_mode_manager_segment is hookable
inline void add_camera_mode_manager_segment(int32_t segmentPtr) {
    AOM_MOD_HOOK(add_camera_mode_manager_segment, segmentPtr);
    if (segmentPtr == 0) {
        return;
    }

    int32_t count = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->count);
    int32_t dataPtr = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->dataAdrs);

    if (count > 0) {
        for (int i = 0; i < count; i++) {
            int32_t entryBase = dataPtr + i * 0x48;

            ::gamecore::SCameraModeManagerParam* const e =
                ::kernel::ps2mem::ps2ptr<::gamecore::SCameraModeManagerParam>(static_cast<std::uint32_t>(entryBase));
            e->recordRefs[1] = entryBase + 0x10;
            e->recordRefs[3] = entryBase + 0x18;
            e->recordRefs[5] = entryBase + 0x20;
            e->recordRefs[7] = entryBase + 0x28;
            e->recordRefs[9] = entryBase + 0x30;
            e->recordRefs[11] = entryBase + 0x38;
            e->recordRefs[13] = entryBase + 0x40;
        }
    }
}

// Exact port of free_camera_mode_manager_segment (PREVIEW GAMECORE 0x401CE250).
// UPGRADED: mods -- free_camera_mode_manager_segment is hookable
inline void free_camera_mode_manager_segment() {
    AOM_MOD_HOOK(free_camera_mode_manager_segment);
    // Empty function in original
}

// Exact port of get_boss_subjective_camera_lws_animation_param (RETAIL GAMECORE 0x401EC2E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE258 -- the script character class word is +0x11F4
// UPGRADED: mods -- get_boss_subjective_camera_lws_animation_param is hookable
inline int32_t get_boss_subjective_camera_lws_animation_param() {
    AOM_MOD_HOOK(get_boss_subjective_camera_lws_animation_param);
    // GAMEUTIL_get_boss_obj() — get current boss object (0x40109118)
    uintptr_t bossObj = static_cast<uintptr_t>(::gamecore::GAMEUTIL_get_boss_obj());

    if (bossObj == 0) {
        return 0;
    }

    // GetScriptCharacterClass(bossObj) (0x40089f28 - MANAGER import, declared file-scope above)
    const ::manager::ScriptCharacterClass* scc = ::manager::GetScriptCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossObj)));  // 401ce270 daddu a0,v1,zero

    return scc->subjectiveCameraLwsAnimationParam;
}

// Exact port of get_game_camera_mode_local_parameter (RETAIL GAMECORE 0x401F29E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D48C0 -- the 16-word retail mode local parameter from the retail records
// UPGRADED: mods -- get_game_camera_mode_local_parameter is hookable
inline void get_game_camera_mode_local_parameter(int32_t* paramOut, char* gameCam) {
    AOM_MOD_HOOK(get_game_camera_mode_local_parameter, paramOut, gameCam);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    int32_t* const o = paramOut;
    auto at = [](uint32_t base, uint32_t off) -> int32_t { return *ps2ptr<const int32_t>(base + off); };

    const uint32_t common = gc->controlBlock.commonParam.addr;  // the control block's param record
    const int32_t mode = gc->curMode;

    o[7] = 0x40900000;   // 4.5
    o[10] = 0x40000000;  // 2.0
    o[13] = 0x3f000000;  // 0.5
    o[14] = 0x42340000;  // 45.0
    o[15] = 0x3f800000;  // 1.0
    for (int i = 0; i < 7; ++i)
        o[i] = 0;
    o[8] = 0x40000000;
    o[9] = 0x40000000;
    o[11] = 0x3f000000;
    o[12] = 0x3f000000;

    auto commonBlock = [&]() {
        for (int i = 0; i < 6; ++i)
            o[1 + i] = at(common, 0x4Cu + 4u * i);
        o[7] = at(common, 0x150);
        for (int i = 0; i < 6; ++i)
            o[8 + i] = at(common, 0x128u + 4u * i);
        o[14] = at(common, 0x160);
        o[15] = at(common, 0x164);
    };

    if (mode == ::gamecore::kGameCameraModeInterestDirReset) {
        o[0] = at(gc->ctrl2D20.modeParam, 4);
        commonBlock();
    } else if (mode == ::gamecore::kGameCameraModeLookAround) {
        const uint32_t p = gc->ctrl2DE0.modeParam;
        o[0] = at(p, 4);
        for (int k = 1; k < 16; ++k)
            o[k] = at(p, 0x90u + 4u * k);
    } else if (mode == ::gamecore::kGameCameraModeBossInterest || mode == ::gamecore::kGameCameraModeObjectInterest) {
        const uint32_t p =
            (mode == ::gamecore::kGameCameraModeBossInterest ? gc->ctrl2ED0.modeParam : gc->ctrl2FF0.modeParam);
        o[0] = at(p, 4);
        for (int k = 1; k < 16; ++k)
            o[k] = at(p, 0xA4u + 4u * k);
    } else if (mode == ::gamecore::kGameCameraModeManual) {
        o[0] = at(gc->ctrl3120.modeParam, 4);
        for (int i = 0; i < 6; ++i)
            o[1 + i] = at(common, 0x4Cu + 4u * i);
        o[14] = at(common, 0x160);
        o[15] = at(common, 0x164);
        if (is_boss_interest_mode_game_camera(gc->prevMode, gameCam) == 1) {
            const uint32_t p = gc->ctrl2ED0.modeParam;
            for (int i = 0; i < 7; ++i)
                o[7 + i] = at(p, 0xC0u + 4u * i);
        } else {
            o[7] = at(common, 0x150);
            for (int i = 0; i < 6; ++i)
                o[8 + i] = at(common, 0x128u + 4u * i);
        }
    } else {
        // Mode 1 and every other mode.
        o[0] = at(gc->ctrl2C44.modeParam, offsetof(::gamecore::SCameraNormalModeParam, modeLocalParam0));
        commonBlock();
    }
}
