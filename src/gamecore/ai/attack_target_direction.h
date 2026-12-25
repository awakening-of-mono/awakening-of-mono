#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../motion/move_ctrl_work_struct.h"

// 0x401f25b8 iterativeCollisionStep: GLOBAL scope.
inline void iterativeCollisionStep(uint8_t* attainPos, uint8_t* dir, int32_t a2_flag, uint8_t* tmpWork);

namespace gamecore {

void wormGroundCollisionTest(uint8_t* tmpWorkBytes, uint8_t* pos);

// Exact port of attackTargetingCalc (RETAIL GAMECORE 0x402136D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F2DD8 -- adds mode 5, the XZ-flattened probe at objCC+0xC0 height
// UPGRADED: mods -- attackTargetingCalc is hookable
inline void attackTargetingCalc(uint8_t* obj, const uint8_t* inputPos) {
    AOM_MOD_HOOK(attackTargetingCalc, obj, inputPos);
    using namespace vu0;

    // Stack space for intermediate calculations
    vec4f stack_0x10;  // sp+16 (s4)
    vec4f stack_0x20;  // sp+32
    vec4f stack_0x30;  // sp+48 (s0)
    vec4f stack_0x40;  // sp+64
    vec4f stack_0x50;  // sp+80

    // Read object structure pointers
    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(obj);
    ::gamecore::WormCtrlWork* const objCCPtr = tmp->wormCtrlWork.get();
    uint32_t mode = objCCPtr->offsetMode;

    // Branch: if mode == 3, do complex calculation
    if (mode == ::gamecore::kWormOffsetGroundAim) {
        // Step 1: Compute and normalize direction (inputPos - obj+0x110)
        vec4f dir = vsub(load(inputPos), load(tmp->localSelfPos));
        store(&stack_0x20, dir);
        dir = normalize3(load(&stack_0x20));
        store(&stack_0x20, dir);

        // Step 2: Scale by 5.0 and add to obj+0x110
        dir = vmulbc_x(load(&stack_0x20), {5.0f, 5.0f, 5.0f, 5.0f});
        vec4f result = vadd(dir, load(tmp->localSelfPos));
        result.w = 1.0f;
        store(&stack_0x10, result);

        // Step 3: Transform by obj+0x60 matrix
        vec4f row0 = load(tmp->base.rotMatrix[0]);
        vec4f row1 = load(tmp->base.rotMatrix[1]);
        vec4f row2 = load(tmp->base.rotMatrix[2]);
        vec4f row3 = load(tmp->base.rotMatrix[3]);
        vec4f transformed = mat4_mul_vec4(row0, row1, row2, row3, load(&stack_0x10));
        store(&stack_0x30, transformed);

        wormGroundCollisionTest(obj, reinterpret_cast<uint8_t*>(&stack_0x30));

        // Step 5: Transform by obj+0x20 matrix
        row0 = load(tmp->base.invRotMatrix[0]);
        row1 = load(tmp->base.invRotMatrix[1]);
        row2 = load(tmp->base.invRotMatrix[2]);
        row3 = load(tmp->base.invRotMatrix[3]);
        transformed = mat4_mul_vec4(row0, row1, row2, row3, load(&stack_0x30));
        store(&stack_0x10, transformed);
    } else if (mode == 5) {
        // Mode 5: the same 5-unit probe flattened to the XZ plane, its height taken from
        // objCC+0xC0 in the obj+0x60 frame, with no ground test.
        vec4f dir = vsub(load(inputPos), load(tmp->localSelfPos));
        dir.y = 0.0f;  // sw zero,36(sp)
        dir = normalize3(dir);
        dir = vmulbc_x(dir, {5.0f, 5.0f, 5.0f, 5.0f});
        vec4f result = vadd(dir, load(tmp->localSelfPos));
        result.w = 1.0f;
        store(&stack_0x10, result);

        vec4f local = mat4_mul_vec4(load(tmp->base.rotMatrix[0]), load(tmp->base.rotMatrix[1]),
                                    load(tmp->base.rotMatrix[2]), load(tmp->base.rotMatrix[3]), load(&stack_0x10));
        local.y = objCCPtr->offsetParamC0;
        store(&stack_0x30, local);
        store(&stack_0x10,
              mat4_mul_vec4(load(tmp->base.invRotMatrix[0]), load(tmp->base.invRotMatrix[1]),
                            load(tmp->base.invRotMatrix[2]), load(tmp->base.invRotMatrix[3]), load(&stack_0x30)));
    } else {
        // any other mode: just copy inputPos to stack
        store(&stack_0x10, load(inputPos));
    }

    // Step 6: Normalize (obj+0x100 - inputPos)
    vec4f dir1 = vsub(load(tmp->localAttainPos), load(inputPos));
    store(&stack_0x40, dir1);
    dir1 = normalize3(load(&stack_0x40));
    store(&stack_0x40, dir1);

    // Step 7: Normalize (inputPos - obj+0x110)
    vec4f dir2 = vsub(load(inputPos), load(tmp->localSelfPos));
    store(&stack_0x50, dir2);
    dir2 = normalize3(load(&stack_0x50));
    store(&stack_0x50, dir2);

    // Step 8: Compute dot products with obj+0xd0
    float dot1 = dot3(load(&stack_0x40), load(tmp->localTargetDir));
    float dot2 = dot3(load(&stack_0x50), load(tmp->localTargetDir));

    vec4f selectedVec;
    if (dot1 < dot2) {
        selectedVec = load(&stack_0x50);
    } else {
        selectedVec = load(tmp->localTargetDir);
    }

    // Step 10: `sq v0,0(sp)` sits in the jal's delay slot, so the selection is parked at sp+0
    // before the call.  a0 = s4 = &stack_0x10, a1 = sp, a2 = 0, a3 = s3 = obj.
    vec4f stack_0x00;
    store(&stack_0x00, selectedVec);
    ::iterativeCollisionStep(reinterpret_cast<uint8_t*>(&stack_0x10), reinterpret_cast<uint8_t*>(&stack_0x00), 0, obj);
}

}  // namespace gamecore
