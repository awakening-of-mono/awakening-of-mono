#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of get_debug_camera_view_angle (PREVIEW GAMECORE 0x401C6B80):
// UPGRADED: mods -- get_debug_camera_view_angle is hookable
//   Returns the debug camera view angle.
inline float get_debug_camera_view_angle() {
    AOM_MOD_HOOK(get_debug_camera_view_angle);
    return debugCameraViewAngle();  // 401c6b88
}

// Exact port of get_debug_camera_view_angle_pointer (PREVIEW GAMECORE 0x401C6B90):
// UPGRADED: mods -- get_debug_camera_view_angle_pointer is hookable
inline float* get_debug_camera_view_angle_pointer() {
    AOM_MOD_HOOK(get_debug_camera_view_angle_pointer);
    return &debugCameraViewAngle();  // 401c6b98
}

// Exact port of is_disp_game_camera_model_ok (PREVIEW GAMECORE 0x401C6BA0):
// UPGRADED: mods -- is_disp_game_camera_model_ok is hookable
inline int32_t is_disp_game_camera_model_ok() {
    AOM_MOD_HOOK(is_disp_game_camera_model_ok);
    return dispGameCameraModelOk();
}

// Exact port of is_disp_game_camera_model_ok_pointer (PREVIEW GAMECORE 0x401C6BB0):
// UPGRADED: mods -- is_disp_game_camera_model_ok_pointer is hookable
//   GAMECORE sect5 symBase 0x40208DF0 + 0x1B74 = 0x4020A964 (.data image seeds it 1); the
//   sibling 0x401C6BA0 loads the same word.
inline int32_t* is_disp_game_camera_model_ok_pointer() {
    AOM_MOD_HOOK(is_disp_game_camera_model_ok_pointer);
    return &dispGameCameraModelOk();
}

}  // namespace gamecore
