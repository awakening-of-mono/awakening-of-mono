#pragma once
#include <cstdint>
#include <cmath>
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of fastLegCtrlIsNearTarget (RETAIL GAMECORE 0x40207F20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E8C70 -- the same body at the retail address
// UPGRADED: mods -- fastLegCtrlIsNearTarget is hookable
inline uint32_t fastLegCtrlIsNearTarget(uint8_t* obj, uint32_t mode) {
    AOM_MOD_HOOK(fastLegCtrlIsNearTarget, obj, mode);
    ::gamecore::FastLegTmpWork* const tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(obj);
    // Load collision/body pointer at obj+0xcc (204)
    uint8_t* collisionData = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->fastLegCtrlWork.addr));
    ::gamecore::FastLegCtrlWork* const fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(collisionData);

    // Check flag at collisionData+52 - if zero, fail immediately
    uint32_t flag = fast->dash;
    if (flag == 0) {
        return 0;
    }

    // Check obj+196 (0xc4) flag
    uint32_t objFlag196 = tmp->base.movePathWork.passage0HasRadius;
    if (objFlag196 != 0) {
        // Load collision radius at collisionData+120 (0x78)
        float radius = fast->fastTurnRate;
        // Multiply by 0.5
        float halfRadius = radius * 0.5f;

        // Load velocity Y component at obj+304 (0x130)
        float velocityY = tmp->targetDirAngle;

        // Check if halfRadius < abs(velocityY)
        if (halfRadius < std::fabs(velocityY)) {
            return 0;
        }
    }

    // Check obj+200 (0xc8) flag
    uint32_t objFlag200 = tmp->base.movePathWork.passage1HasRadius;
    if (objFlag200 != 0) {
        // Load distance at obj+316 (0x13c)
        float distance = tmp->attainDist;
        float motionTravelDist = fast->runMotionSpeed;

        // Compute ratio
        float ratio = ::vu0::ps2_div(distance, motionTravelDist);

        // Check if ratio < 1.0
        if (ratio < 1.0f) {
            // Load collision radius again
            float radius = fast->fastTurnRate;
            float halfRadius = radius * 0.5f;

            // Load velocity Z component at obj+308 (0x134)
            float velocityZ = tmp->pathDirAngle;

            // Check if halfRadius < abs(velocityZ)
            if (halfRadius < std::fabs(velocityZ)) {
                return 0;
            }
        }
    }

    // If mode is 0, return 1 (success)
    if (mode == 0) {
        return 1;
    }

    // Check flag at collisionData+48 (0x30)
    uint32_t collisionFlag48 = fast->finalAttainWalk;
    if (collisionFlag48 == 0) {
        return 1;
    }

    // Final proximity check
    float velocityY = tmp->targetDirAngle;
    float radius = fast->fastTurnRate;
    float distance = tmp->attainDist;
    float motionTravelDist = fast->runMotionSpeed;

    // Compute ratios
    float distanceRatio = ::vu0::ps2_div(distance, motionTravelDist);
    float velocityRatio = ::vu0::ps2_div(std::fabs(velocityY), radius);

    // 40207FF8 c.olt.s f2,f0; bc1fl clears v0 only when the compare is false.
    if (velocityRatio < distanceRatio) {
        return 1;
    }

    return 0;
}

}  // namespace gamecore
