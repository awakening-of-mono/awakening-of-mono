#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

// Forward declarations for boss status
extern void scrRun();  // Yield to scheduler

uint64_t nico_GetCharacterParentGPAttr(void* charaObj, uint64_t attrMask);

}  // namespace gamecore

#include "../boss/boss_stage_init.h"
#include "home_test_anim.h"

#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===
