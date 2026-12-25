#pragma once

#include "../../ios/isys_accessors.h"

#include "../../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Bind authoritative manager::ExecObjectAnimation (MANAGER 0x40287750, not variadic shim).
// ABI: a0=obj, a1=param2, f12, f13.
namespace manager {
uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float f12, float f13);
}

namespace gamecore {


// --- NICO script task patterns ---
// All NICO tasks follow one of these patterns:




// --- Simple accessor ports ---



// gStatGetGObjAdrs(param):
//   return *(int*)(param + 0xc);
// Returns the game object address at offset 0x0c in the status entry.
constexpr int GOBJ_ADRS_OFFSET = 0x0c;

// Exact port of scriptFiberMainLoopEmpty2 (PREVIEW GAMECORE 0x40119B00)
// Name invented: not in the binary

// --- Script Hook Functions ---

// bgmGetSeq is defined in src/gamecore/audio/bgm.h (gamecore::bgmGetSeq).
#include "../../audio/bgm.h"

// Forward declarations
extern void scrRun();
extern void scrRunM(int count);
}  // namespace gamecore
