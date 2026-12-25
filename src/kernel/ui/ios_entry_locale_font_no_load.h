#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosEntryLocaleFontNoLoad (PREVIEW KERNEL 0x4001BA48). Nothing is deferred and no font is
// UPGRADED: mods -- iosEntryLocaleFontNoLoad is hookable
inline std::int32_t iosEntryLocaleFontNoLoad(std::int32_t texHandle, const void* desc) {
    AOM_MOD_HOOK(iosEntryLocaleFontNoLoad, texHandle, desc);
    FontInfo* const dst = ::kernel::ps2mem::ps2ptr<FontInfo>(static_cast<std::uint32_t>(cell::kernel::fontInfoTable));
    std::memcpy(dst, desc, 32);  // ldl/ldr + sdl/sdr x4
    dst->dataBase = texHandle;   // sw a0,8(v1) -- AFTER the copy
    return texHandle;            // daddu v0,a0,zero
}

}  // namespace kernel
