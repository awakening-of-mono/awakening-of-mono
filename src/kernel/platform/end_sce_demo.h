#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of endSCEDemo (PREVIEW KERNEL 0x40006D08):
// UPGRADED: mods -- endSCEDemo is hookable
inline void endSCEDemo() {
    AOM_MOD_HOOK(endSCEDemo);
    /* no-op leaf in the binary: `jr ra / nop`, reads no register */
}

}  // namespace kernel
