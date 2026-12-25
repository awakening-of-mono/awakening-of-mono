#pragma once
#include <cstdint>
#include <cmath>
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of horseCtrlIsNearTarget (PREVIEW GAMECORE 0x401EBA48)
// Name invented: not in the binary
// UPGRADED: mods -- horseCtrlIsNearTarget is hookable
inline uint32_t horseCtrlIsNearTarget(uint8_t* obj, uint32_t mode) {
    AOM_MOD_HOOK(horseCtrlIsNearTarget, obj, mode);
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(obj);
    ::gamecore::HorseCtrlWork* ctrlWork = tmp->horseCtrlWork.get();

    uint32_t dash = static_cast<uint32_t>(ctrlWork->dash);
    if (dash == 0) {
        return 0;
    }

    uint32_t passage0HasRadius = tmp->base.movePathWork.passage0HasRadius;
    if (passage0HasRadius != 0) {
        float rotationLimit = ctrlWork->rotationLimit;
        float halfRotationLimit = rotationLimit * 0.5f;
        float targetDirAngle = tmp->targetDirAngle;
        if (halfRotationLimit < std::fabs(targetDirAngle)) {
            return 0;
        }
    }

    uint32_t passage1HasRadius = tmp->base.movePathWork.passage1HasRadius;
    if (passage1HasRadius != 0) {
        float distance = tmp->attainDist;
        float moveSpeed = ctrlWork->moveSpeed;
        float ratio = ::vu0::ps2_div(distance, moveSpeed);
        if (ratio < 1.0f) {
            float rotationLimit = ctrlWork->rotationLimit;
            float halfRotationLimit = rotationLimit * 0.5f;
            float pathDirAngle = tmp->pathDirAngle;
            if (halfRotationLimit < std::fabs(pathDirAngle)) {
                return 0;
            }
        }
    }

    if (mode == 0) {
        float distance = tmp->attainDist;
        float moveSpeed = ctrlWork->moveSpeed;
        float ratio = ::vu0::ps2_div(distance, moveSpeed);
        if (ratio < 1.0f) {
            float rotationLimit = ctrlWork->rotationLimit;
            float pathDirAngle = tmp->pathDirAngle;
            float halfRotationLimit = rotationLimit * 0.5f;
            if (halfRotationLimit < std::fabs(pathDirAngle)) {
                return 0;
            }
        }
        return 1;
    }

    uint32_t finalAttainWalk = static_cast<uint32_t>(ctrlWork->finalAttainWalk);
    if (finalAttainWalk == 0) {
        return 1;
    }

    float distance = tmp->attainDist;
    if (!(9.0f < distance)) {
        return 0;
    }

    float moveSpeed = ctrlWork->moveSpeed;
    float distanceRatio = ::vu0::ps2_div(distance, moveSpeed);
    float targetDirAngle = tmp->targetDirAngle;
    float rotationLimit = ctrlWork->rotationLimit;
    float angleRatio = ::vu0::ps2_div(std::fabs(targetDirAngle), rotationLimit);

    return (angleRatio < distanceRatio) ? 1 : 0;
}

}  // namespace gamecore
