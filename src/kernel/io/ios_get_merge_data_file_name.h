#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of IosGetMergeDataFileName (PREVIEW KERNEL 0x400096E8):
// UPGRADED: mods -- IosGetMergeDataFileName is hookable
inline const char* IosGetMergeDataFileName() {
    AOM_MOD_HOOK(IosGetMergeDataFileName);
    return "\\NICO.DAT;1";
}

}  // namespace kernel
