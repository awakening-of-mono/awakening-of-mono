#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosSrpWaitDMA (PREVIEW KERNEL 0x40006218). Six instructions, and it does NOT do
// UPGRADED: mods -- iosSrpWaitDMA is hookable
inline void iosSrpWaitDMA() {
    AOM_MOD_HOOK(iosSrpWaitDMA);
    iosWaitDMA();
}

}  // namespace kernel
