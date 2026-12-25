#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

// Forward declarations for KERNEL functions

// UNRECOVERABLE: the position of the two GPR parameters relative to the four FP ones. The
//   binary reads f12/f13/f14/f15 and a0/a1 out of independent PS2 EABI pools, so
//   (float x4, int x2) and (int x2, float x4) are byte-identical there; they are not on the
//   host. CHOICE floats-first, tie-broken by the forwarder above and by this file's own call
//   site.
// The 5th parameter is an out-POINTER in the binary (0x400555FC `sw v0,0(a0)`, guarded by
//   0x400555F4 `beq a0,zero`).

// Forward declarations

}  // namespace gamecore

#include "yaw_pitch_cntrl_getters.h"

#include "nico_script_funcs.h"
// === end transitional wrapper ===
