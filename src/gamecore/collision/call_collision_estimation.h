#pragma once

#include <cstdint>
#include "estimated_collision.h"
#include "../motion/move_ctrl_work_struct.h"

// Exact port of callCollisionEstimation (PREVIEW GAMECORE 0x401EBE08)
// Name invented: not in the binary
// UPGRADED: mods -- callCollisionEstimation is hookable
//   Wrapper that tail-calls chkEstimatCollisionCore with horseTmpWork+0x120 as vec4
//   and f14 loaded from *(horseTmpWork+0xCC)+0x68.
inline std::uint64_t callCollisionEstimation(std::uint8_t* horseTmpWork, std::uint32_t flag, void* unreadA2,
                                             std::uint8_t* unreadA3, float estimateRadius, float estimateAngle) {
    AOM_MOD_HOOK(callCollisionEstimation, horseTmpWork, flag, unreadA2, unreadA3, estimateRadius, estimateAngle);
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(horseTmpWork);
    float estimateScale = tmp->horseCtrlWork->estimateScale;
    return chkEstimatCollisionCore(horseTmpWork, flag, reinterpret_cast<std::uint8_t*>(tmp->attainPos), estimateRadius,
                                   estimateAngle, estimateScale);
}
