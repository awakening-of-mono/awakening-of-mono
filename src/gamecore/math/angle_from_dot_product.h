#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"
#include <cstdint>

// Exact port of normalizedAngleFromDotProduct (PREVIEW GAMECORE 0x401BCA30)
// Name invented: not in the binary
// UPGRADED: mods -- normalizedAngleFromDotProduct is hookable
inline float normalizedAngleFromDotProduct(const uint8_t* vecA, const uint8_t* vecB) {
    AOM_MOD_HOOK(normalizedAngleFromDotProduct, vecA, vecB);
    using namespace vu0;

    // Load vectors
    vec4f vf5 = load(vecA);
    vec4f vf6 = load(vecB);

    // Compute dot product (3D)
    // The VU0 pattern uses vmul + accumulator chain, but the high-level
    // dot3 helper produces the same result
    float dotProduct = dot3(vf5, vf6);

    // Call acos
    float angle = ::kernel::iosGetACosfExact(dotProduct);

    // Normalize: (π/2 - angle) / (π/2)
    constexpr float HALF_PI = 0x1.921fb40000000p+0;  // 0x3fc90fda
    float result = ::vu0::ps2_div((HALF_PI - angle), HALF_PI);

    return result;
}
