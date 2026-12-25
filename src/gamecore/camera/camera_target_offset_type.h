#pragma once
#include <cstdint>
#include "camera_control_block_struct.h"

namespace gamecore {

// Exact port of isTargetOffsetType3or4 (PREVIEW GAMECORE 0x401C4010)
// (3 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isTargetOffsetType3or4 is hookable
// Checks if input value is 3 or 4
inline uint32_t isTargetOffsetType3or4(uint32_t offsetType) {
    AOM_MOD_HOOK(isTargetOffsetType3or4, offsetType);
    uint32_t v0;

    v0 = offsetType - 3;
    // sltiu v0,v0,2 in delay slot
    v0 = (v0 < 2) ? 1 : 0;

    return v0;
}

// Exact port of isTargetOffsetType1or2 (PREVIEW GAMECORE 0x401C4020)
// (3 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isTargetOffsetType1or2 is hookable
// Checks if input value is 1 or 2
inline uint32_t isTargetOffsetType1or2(uint32_t offsetType) {
    AOM_MOD_HOOK(isTargetOffsetType1or2, offsetType);
    uint32_t v0;

    v0 = offsetType - 1;
    // sltiu v0,v0,2 in delay slot
    v0 = (v0 < 2) ? 1 : 0;

    return v0;
}

// Exact port of isTargetVisibleNowGameCamera (RETAIL GAMECORE 0x401E2908)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4428 -- the target visibility word is at control block +0x564
// UPGRADED: mods -- isTargetVisibleNowGameCamera is hookable
// +0x564 is target_visibility (+0x520) +0x44: CAM_is_visible_now_target_visibility's test.
inline uint32_t isTargetVisibleNowGameCamera(::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(isTargetVisibleNowGameCamera, controlBlock);
    uint32_t v0;

    v0 = static_cast<uint32_t>(controlBlock->targetVisibility.visibleWord);
    // sltiu v0,v0,1 in delay slot
    v0 = (v0 < 1) ? 1 : 0;

    return v0;
}

}  // namespace gamecore
