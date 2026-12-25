#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "angle_from_dot_product.h"  // normalizedAngleFromDotProduct (0x401bca30)
#include <cstdint>
#include "../camera/camera_control_block_struct.h"
#include "../camera/camera_slope_cntrl_struct.h"

float getAngleInRadians(const float* plane);

namespace gamecore {

// Exact port of computeDirectionWeight (RETAIL GAMECORE 0x401DAF10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BC918 -- the common param flag is at +0xE8; the 80-degree word is 0x3FB2B8C2
// UPGRADED: mods -- computeDirectionWeight is hookable
inline void computeDirectionWeight(uint8_t* obj, ::gamecore::CameraControlBlock* contextArray, uint8_t* normalizedDir) {
    AOM_MOD_HOOK(computeDirectionWeight, obj, contextArray, normalizedDir);
    ::gamecore::CameraSlopeCntrl* const cw = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(obj);
    using namespace vu0;

    // Initialize fields
    cw->groundSlopeAngle = 0.0f;
    cw->directionWeight = 0.0f;

    // Check condition: contextArray[0]->field_0xe8 == 1
    ::gamecore::SCameraModeCommonParam* const ctx = contextArray->commonParam.get();
    int flag = ctx->slopeDirectionWeight;

    if (flag != 1) {
        return;
    }

    // Check obj+0x40 field
    if (cw->filter40.exist != 1) {
        return;
    }

    // Call getAngleInRadians with obj+0x60 (a quadword vector pointer)
    float weight = ::getAngleInRadians(cw->filter40.plane);

    // Store weight
    cw->groundSlopeAngle = weight;

    // Check threshold: 0.0 < weight <= 80 degrees
    if (weight <= 0.0f) {
        return;
    }

    const float threshold = 0x1.657184p+0f;  // 0x3FB2B8C2
    if (weight > threshold) {
        return;
    }

    // VU0: normalize direction vector with y component zeroed
    vec4f direction = load(cw->filter40.plane);

    // Zero the Y component
    direction.y = 0.0f;

    // VU0: normalize
    vec4f dirSq = vmul(direction, direction);
    float lenSq = dirSq.x + dirSq.y + dirSq.z;  // dot product
    float Q = ::vu0::vrsqrt(1.0f, lenSq);       // vrsqrt
    vec4f normalized = vmulq(direction, Q);

    float finalWeight = normalizedAngleFromDotProduct(reinterpret_cast<const uint8_t*>(&normalized), normalizedDir);

    // Store final weight
    cw->directionWeight = finalWeight;
}

}  // namespace gamecore
