#pragma once

#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {

extern int32_t DldSysUndefSymbol;

// --- Wind data accessor functions ---

// Exact port of add_wind_segment (PREVIEW MANAGER 0x402C0CA8):
// UPGRADED: mods -- add_wind_segment is hookable
inline void add_wind_segment() {
    AOM_MOD_HOOK(add_wind_segment);
    // Intentionally empty — original is just "return;"
}

constexpr int WIND_EMITTER_TYPE_SPHERE = 0;

// dynamic_cast_to_wind_emitter_box:
//   if (param == 0 || *(int*)param != 1) return 0;
//   return param;
constexpr int WIND_EMITTER_TYPE_BOX = 1;

// dynamic_cast_to_wind_emitter_judge_volume:
//   if (param == 0 || *(int*)param != 2) return 0;
//   return param;
constexpr int WIND_EMITTER_TYPE_JUDGE_VOL = 2;

constexpr int WIND_EFFECT_ENTRY_SIZE = 0x18;  // 24 bytes per entry

// Exact port of get_wind_effect_data (PREVIEW MANAGER 0x402bfc28):

// Retained (now unused in this file): the survivor lives elsewhere, but leaving the include
// keeps wind.h's prefix unchanged for whoever activates it.
#include "../../kernel/math/vu0_intrinsics.h"

// ==========================================
// Wind Geometry Update Functions
// ==========================================

// Forward declare external dependencies for updateSEGeo
extern "C" {
int32_t kickEffect(int32_t animeNode, int32_t obj, int32_t parentObj, int32_t linkGroup, uint8_t* transform);
}

// Forward declaration for wind-zone collector (body in collision/check_under_variable_xz_surface.h)
extern "C" int32_t collectWindZones(int32_t windGeoPtr);

namespace dyncoll_b31 {
inline void evalWindZoneElementVector(void* out, int32_t entry, int32_t vsrc, float strength, float lengthSq);
}  // namespace dyncoll_b31

float* GetWindVector(float* outLength, int32_t windGeoPtr);

}  // namespace manager

#include "wind_includes.h"
#include "../animation/update_object_geo.h"
// === end transitional wrapper ===
