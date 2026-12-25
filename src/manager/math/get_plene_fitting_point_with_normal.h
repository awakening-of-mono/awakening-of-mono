#pragma once

#include <cstdint>

namespace manager {

// Exact port of GetPleneFittingPointWithNormal (PREVIEW MANAGER 0x40263C80):
// UPGRADED: mods -- GetPleneFittingPointWithNormal is hookable
inline void GetPleneFittingPointWithNormal(float* out, const float* plane, const float* point, const float* dir) {
    AOM_MOD_HOOK(GetPleneFittingPointWithNormal, out, plane, point, dir);
    // d = dot3(point, direction) — cosine of angle between them
    float d = point[0] * dir[0] + point[1] * dir[1] + point[2] * dir[2];
    if (d == 0.0f) {
        // Direction perpendicular to normal — just copy point
        out[0] = point[0];
        out[1] = point[1];
        out[2] = point[2];
        out[3] = point[3];
        return;
    }
    // Compute signed distance from point to plane
    float planeDist = plane[0] * point[0] + plane[1] * point[1] + plane[2] * point[2] + plane[3];
    // Move along direction to reach the plane surface
    float t = ::vu0::ps2_div(-planeDist, d);
    out[0] = point[0] + dir[0] * t;
    out[1] = point[1] + dir[1] * t;
    out[2] = point[2] + dir[2] * t;
    out[3] = point[3] + dir[3] * t;
}

}  // namespace manager

#include "../geometry/geometry_pointer.h"
#include "../root_dynamics/root_dynamics_motion.h"
// === end transitional wrapper ===
