#pragma once

#include "game_camera_struct.h"
#include "camera_decls.h"

namespace gamecore {
// Exact port of is_hit_leave_plane_game_camera (RETAIL GAMECORE 0x401EBD00).
// UPGRADED: mods -- is_hit_leave_plane_game_camera is hookable
// Retail-anchored: the name is in no preview table, so this body cannot be exercised in a
// preview run.
inline int is_hit_leave_plane_game_camera(void* cameraData) {
    AOM_MOD_HOOK(is_hit_leave_plane_game_camera, cameraData);
    return is_pass_camera_etc_condition(::kCamEtcCondLeavePlane,
                                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                            &static_cast<::gamecore::GameCamera*>(cameraData)->etcCondition)));
}

}  // namespace gamecore
