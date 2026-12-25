#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
void* get_fixed_point_type_camera_lws_animation();
}

#include "lws_mode_flag.h"

// Exact port of is_lws_fixed_point_mode (PREVIEW GAMECORE 0x401CE318):
// UPGRADED: mods -- is_lws_fixed_point_mode is hookable
inline std::uintptr_t is_lws_fixed_point_mode(uint64_t lwsModeObj) {
    AOM_MOD_HOOK(is_lws_fixed_point_mode, lwsModeObj);
    std::uintptr_t fixedPointType =
        reinterpret_cast<std::uintptr_t>(::manager::get_fixed_point_type_camera_lws_animation());
    return ::setLwsModeFlag(reinterpret_cast<void*>(static_cast<std::uintptr_t>(lwsModeObj)), fixedPointType);
}
