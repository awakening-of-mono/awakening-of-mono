#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of CompareString16 (PREVIEW KERNEL 0x4000BDA0):
// UPGRADED: mods -- CompareString16 is hookable
inline int32_t CompareString16(const void* a, const void* b) {
    AOM_MOD_HOOK(CompareString16, a, b);
    const uint64_t* pa = static_cast<const uint64_t*>(a);
    const uint64_t* pb = static_cast<const uint64_t*>(b);
    uint64_t diff = (pa[0] ^ pb[0]) | (pa[1] ^ pb[1]);
    return diff != 0 ? 1 : 0;
}

}  // namespace kernel
