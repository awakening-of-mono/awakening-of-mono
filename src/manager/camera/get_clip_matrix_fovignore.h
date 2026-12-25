#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

namespace manager {

// Exact port of get_clip_matrix_fovignore (RETAIL MANAGER 0x402EBBA0)
// UPGRADED: mods -- get_clip_matrix_fovignore is hookable
//   Returns pointer to clip matrix with FOV ignore (offset 0xe0 from base)
inline int32_t get_clip_matrix_fovignore(int32_t basePtr) {
    AOM_MOD_HOOK(get_clip_matrix_fovignore, basePtr);
    return basePtr + 0xe0;
}

}  // namespace manager
