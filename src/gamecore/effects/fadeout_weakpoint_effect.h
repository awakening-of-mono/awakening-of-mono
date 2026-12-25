#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // kernel::ps2mem::ps2lowp -- sub-64KB scratch at 0x6e90

extern void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* src1, const uint32_t* src2);

#ifndef initNicoEntity_DECLARED
#define initNicoEntity_DECLARED
void initNicoEntity(int* obj, std::int32_t flag);
#endif

// findClosestSkinnedVertex (0x40147390): re-ported in effects/blood_effect.h,
// beside its one caller effect_death.

// fadeout_weakpoint_effect (RETAIL GAMECORE 0x4014DB30): gamecore::fadeout_weakpoint_effect,
// player/player_clear_lws.h.

#include "blood_effect.h"
// === end transitional wrapper ===
