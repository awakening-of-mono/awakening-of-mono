#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosCreateIopMgr (PREVIEW KERNEL 0x40000FB8).
// UPGRADED: mods -- iosCreateIopMgr is hookable
inline void iosCreateIopMgr() {
    AOM_MOD_HOOK(iosCreateIopMgr);
    /* 0x40000FB8 is `jr ra` + `nop` — faithfully empty */
}

// Exact port of iosEE2IopEndChk (PREVIEW KERNEL 0x40000FB0).
// UPGRADED: mods -- iosEE2IopEndChk is hookable
inline int32_t iosEE2IopEndChk() {
    AOM_MOD_HOOK(iosEE2IopEndChk);
    return 1; /* always done — no IOP */
}

}  // namespace kernel
