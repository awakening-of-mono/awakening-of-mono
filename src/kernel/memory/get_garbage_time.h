#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of GetGarbageTime (PREVIEW KERNEL 0x4001A4C8):
// UPGRADED: mods -- GetGarbageTime is hookable
inline std::uint64_t GetGarbageTime() {
    AOM_MOD_HOOK(GetGarbageTime);
    return ::garbageTime();
}

}  // namespace kernel
