#pragma once

#include <cstdint>
#include "../../kernel/platform/platform_backend.h"
#include "../game_util.h"
#include "debug_includes.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {

// Forward declarations for unknown MANAGER functions

// UNRECOVERABLE: the ORDER of the two floats against the two pointers. 0x402014D0 reads
// a0/a1 (0x400514DC/E4) and f12/f13 (0x400514F8/F0), and the PS2 EABI draws GPR and FP
// arguments from independent pools, so (float,float,float*,float*) and
// (float*,float*,float,float) compile to byte-identical code. CHOICE: floats first, as
// spelled below -- tie-breaker is that this was already the tree's only 4-argument
// spelling, so every call site converged onto it. The COUNT is not a choice: four.
// Exact port of DEBUG_get_2d_font_disp_position (RETAIL MANAGER 0x40201500)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402014D0 -- the draw-screen size
// UPGRADED: mods -- DEBUG_get_2d_font_disp_position is hookable
inline void DEBUG_get_2d_font_disp_position(float normX, float normY, float* outX, float* outY) {
    AOM_MOD_HOOK(DEBUG_get_2d_font_disp_position, normX, normY, outX, outY);
    int width_min = ::kernel::getDrawScreenWidth();
    int width_max = ::kernel::getDrawScreenWidth();
    *outX = (float)(-width_min) * 0.5f + (float)width_max * normX;

    int height_min = ::kernel::getDrawScreenHeight();
    int height_max = ::kernel::getDrawScreenHeight();
    *outY = (float)(-height_min) * 0.5f + (float)height_max * normY;
}

// String constant for DEBUG_disp_collision_attribute_info_extend (referenced at 0x40315558)
static const char* s_emptyStr = "";

// Exact port of GetLayoutParentObj (PREVIEW MANAGER 0x40270b30):
//   Returns result of GetGeometryPointerObject(param+0xc0) if param+0x124 != 0, else returns 0.
//   Simple gate function checking field at +0x124 before calling helper.
int GetLayoutParentObj(
    uint8_t*
        layoutClassRaw);  // re-emit collapsed -> canonical in geometry/get_layout_root_matrix.h (disasm-RE EQUIVALENT)

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
