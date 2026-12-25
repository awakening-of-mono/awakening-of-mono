#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"

namespace gamecore {

// ========================================================================
// Camera collision group accessors — ported from decompiled GAMECORE.XFF
// ========================================================================

// ========================================================================
// Debug camera state — global variables for debug display
// ========================================================================

// Exact port of update_debug_camera_yaw_pitch (PREVIEW GAMECORE 0x401C6B58):
// UPGRADED: mods -- update_debug_camera_yaw_pitch is hookable
inline void update_debug_camera_yaw_pitch(const void* dirVec) {
    AOM_MOD_HOOK(update_debug_camera_yaw_pitch, dirVec);
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraYaw)),    // 401c6b74
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraPitch)),  // 401c6b6c
        static_cast<const float*>(dirVec));
}

// ========================================================================
// Camera place status subsystem — tracks camera position/state in world
// ========================================================================

// Forward declaration for status manager functions (ported in status_manager.h)
int32_t GAMEUTIL_get_cur_status_status_manager(void* statusMgr);
bool GAMEUTIL_is_status_change_status_manager(void* statusMgr);

// ========================================================================
// Camera distance to look-at subsystem — manages camera distance from target
// ========================================================================

// ========================================================================
// Camera target lost/visible angle subsystem
// ========================================================================

// ========================================================================
// Game camera param manager — manages camera mode parameters
// ========================================================================

// ========================================================================
// Camera default angle subsystem
// ========================================================================

// Exact port of get_object_interest_mode_target_game_camera (RETAIL GAMECORE 0x401EBCA8):
// UPGRADED: mods -- get_object_interest_mode_target_game_camera is hookable
// Returns object interest mode target value at gameCam + 0x3110.
inline int32_t get_object_interest_mode_target_game_camera(const char* gameCam) {
    AOM_MOD_HOOK(get_object_interest_mode_target_game_camera, gameCam);
    return reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->ctrl2FF0.objectInterestTarget;
}

// Exact port of set_object_interest_mode_target_game_camera (RETAIL GAMECORE 0x401EBCA0):
// UPGRADED: mods -- set_object_interest_mode_target_game_camera is hookable
// Sets object interest mode target value at gameCam + 0x3110.
inline void set_object_interest_mode_target_game_camera(char* gameCam, int32_t target) {
    AOM_MOD_HOOK(set_object_interest_mode_target_game_camera, gameCam, target);
    reinterpret_cast<::gamecore::GameCamera*>(gameCam)->ctrl2FF0.objectInterestTarget = target;
}

// ========================================================================
// Camera subsystem constructors — ported from decompiled GAMECORE.XFF
// ========================================================================

}  // namespace gamecore
