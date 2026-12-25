#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosInitCurrentMatrix (PREVIEW KERNEL 0x4000BDD0):
// Exact port of iosInitCurrentMatrix (PREVIEW KERNEL 0x4000BDD0)
// UPGRADED: mods -- iosInitCurrentMatrix is hookable
// kernel_full_KERNEL_XFF_symbols.txt:168
inline void iosInitCurrentMatrix() {
    AOM_MOD_HOOK(iosInitCurrentMatrix);
    IosMatrixState& st = getMatrixState();
    st.current = Mat4{{{1.0f, 0.0f, 0.0f, 0.0f},    // vf1  (4000bddc)
                       {0.0f, 1.0f, 0.0f, 0.0f},    // vf2  (4000bdd8)
                       {0.0f, 0.0f, 1.0f, 0.0f},    // vf3  (4000bdd4)
                       {0.0f, 0.0f, 0.0f, 1.0f}}};  // vf4  (4000bdd0, = vf0)
    st.stackPtr = 0;                                // 4000bde0 viaddi vi15,vi0,0
}

}  // namespace kernel
