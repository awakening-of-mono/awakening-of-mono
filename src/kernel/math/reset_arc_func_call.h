#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of resetArcFuncCall (PREVIEW KERNEL 0x40011508):
// UPGRADED: mods -- resetArcFuncCall is hookable
inline void resetArcFuncCall() {
    AOM_MOD_HOOK(resetArcFuncCall);
    arcFuncCallA() = 0;
    arcFuncCallB() = 0;
    arcFuncCallC() = 0;
    arcFuncCallD() = 0;
}

}  // namespace kernel
