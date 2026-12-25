#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Exact port of get_camera_obj (PREVIEW GAMECORE 0x401C5298):
// UPGRADED: mods -- get_camera_obj is hookable
//   Returns uint32_t value at obj+0. Single-instruction leaf getter.
inline uint32_t get_camera_obj(void* obj) {
    AOM_MOD_HOOK(get_camera_obj, obj);
    return *(uint32_t*)obj;
}
