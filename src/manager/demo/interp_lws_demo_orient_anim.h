#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../motion/anim_obj_def_struct.h"
#include "../motion/motion_kind_struct.h"
#include "../animation/anim_keyframe_quat_lerp_and_motion_float_frame.h"
#include <cstdint>
#include <cstring>

namespace manager {

void resourceRot(int32_t a, void* quat, int32_t c, uint32_t d, int32_t e);  // resourceRot 0x40239298
void GetMotionNS_RootInfo(void* param1, float* out, uint8_t* nodeData, int32_t nodeIdx, float startFrame,
                          float endFrame, float scale);  // 0x40238560

// Exact port of interpLwsDemoOrientAnim (PREVIEW MANAGER 0x40277140)
// Name invented: not in the binary
// UPGRADED: mods -- interpLwsDemoOrientAnim is hookable
//
// UNRECOVERABLE: the C parameter ORDER.  PS2 EABI takes a0..t3 + three stack slots from the GPR
// pool and f12..f14 from the FP pool independently, so the float positions are not in the
// binary.  CHOICE: GPRs in register order, then the stack slots, floats last (tie-breaker: the
// repo's GetMotionNS_RootInfo / getMotionFloatFrame convention).
//
// The frame cells s8+0..s8+0x4F and the two `subu sp,sp,count*16` buffers have their ADDRESSES
// passed to callees as 32-bit words, so they live in a low-4GB partition reset on return.
inline void interpLwsDemoOrientAnim(uint8_t* outPos, uint8_t* outRoot, uint8_t* quats, uint8_t* animation,
                                    uint8_t* motion, uint8_t* motion2, uint8_t* rootOffset, uint8_t* rootDelta,
                                    uint8_t* stk0_quats, int32_t stk1_count, int32_t stk2_animIdx, float rootWeight,
                                    float rotWeight, float posWeight) {
    AOM_MOD_HOOK(interpLwsDemoOrientAnim, outPos, outRoot, quats, animation, motion, motion2, rootOffset, rootDelta,
                 stk0_quats, stk1_count, stk2_animIdx, rootWeight, rotWeight, posWeight);
    using namespace vu0;

    static thread_local const std::uintptr_t s_part = ::kernel::ps2mem::createPartition(0x80 + 2 * 0x10000, 0x10);
    const int32_t count = stk1_count;  // 400c71ac
    const std::size_t dynBytes = static_cast<std::size_t>(count > 0 ? count : 0) << 4;
    uint8_t* const fr = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(s_part, 0x80, 0x10));
    uint8_t* const dyn1 = static_cast<uint8_t*>(  // 400c71c4 sp -= count*16
        ::kernel::ps2mem::mallocAlign(s_part, dynBytes, 0x10));

    uint8_t* const obj2Chain = (motion2 != nullptr) ? motion2 + 80 : nullptr;

    // 400c71d8 getAnimObjResource(t0+80)
    uint8_t* const res = static_cast<uint8_t*>(
        getAnimObjResource(reinterpret_cast<uint32_t*>(&reinterpret_cast<::manager::MotionKind*>(motion)->ref50)));
    const int32_t rowOff = stk2_animIdx * 12;  // 400c71e0..f4

    if (obj2Chain != nullptr) {
        uint8_t* const res2 = static_cast<uint8_t*>(  // 400c7200
            getAnimObjResource(reinterpret_cast<uint32_t*>(obj2Chain)));
        const uint32_t row = reinterpret_cast<const ::manager::AnimObjResource*>(res2)->nodeRecs + rowOff;
        getPosPQSAnimIntFrame(
            reinterpret_cast<float*>(fr),  // 400c7218
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::AnimObjResourceNode>(row)->nodeData), 0);
        GetMotionIntFrame(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dyn1)),
                          static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(obj2Chain)), 0,
                          static_cast<uint32_t>(count));  // 400c722c
        resourceRot(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dyn1))), fr,
                    0,  // 400c7244
                    *reinterpret_cast<uint32_t*>(motion2 + 52), 0);
    } else {
        const uint32_t row = reinterpret_cast<const ::manager::AnimObjResource*>(res)->nodeRecs + rowOff;
        getPosPQSAnimIntFrame(
            reinterpret_cast<float*>(fr),  // 400c7260
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::AnimObjResourceNode>(row)->nodeData), 0);
        GetMotionIntFrame(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dyn1)),
                          static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
                              &reinterpret_cast<::manager::MotionKind*>(motion)->ref50)),
                          0,
                          static_cast<uint32_t>(count));  // 400c7274
        resourceRot(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dyn1))), fr,
                    0,  // 400c728c
                    reinterpret_cast<::manager::MotionKind*>(motion)->rootRotMode, 0);
    }

    // 400c72b8 second `subu sp,sp,((count-1)<<4)+16`
    uint8_t* const dyn2 = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(s_part, dynBytes, 0x10));

    GetMotionNS_RootInfo(fr + 32, reinterpret_cast<float*>(fr + 48), res,  // 400c72cc
                         stk2_animIdx, *reinterpret_cast<float*>(animation + 8),
                         *reinterpret_cast<float*>(animation + 12), rootWeight);
    getMotionFloatFrame(dyn2, res, static_cast<uint32_t>(count),  // 400c72e0
                        *reinterpret_cast<float*>(animation + 8));
    resourceRot(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dyn2))),
                fr + 32,  // 400c7300
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(fr + 48))),
                reinterpret_cast<::manager::MotionKind*>(motion)->rootRotMode, 0);

    uint8_t* const delta = fr + 16;               // s4 = s8+16
    store(delta, vsub(load(fr + 32), load(fr)));  // 400c7308..14

    for (int32_t i = 0; i < count; ++i) {  // 400c7318..48
        ::kernel::DivQuaternion(reinterpret_cast<float*>(dyn2 + i * 16), reinterpret_cast<const float*>(dyn1 + i * 16),
                                reinterpret_cast<const float*>(dyn2 + i * 16));
    }

    uint8_t* const tmp = fr + 64;
    if (posWeight < 1.0f && reinterpret_cast<const uint32_t&>(lwsDemoOrientInterpFlag()) != 0) {
        const vec4f u = vsubbc_x(VF00, qmtc2(posWeight));  // 400c7378..8c: vsubbc.w.x, lane w used
        store(rootOffset, vmaddbc_xyz_w(vmulbc_xyz_x(load(delta), qmtc2(posWeight)), load(rootOffset), u));
        std::memcpy(delta, rootOffset, 16);    // 400c7394/9c
        for (int32_t i = 0; i < count; ++i) {  // 400c73a8..54
            uint8_t* const q = stk0_quats + i * 16;
            std::memcpy(tmp, q, 16);
            // 400c73c0..7440: shortest-arc lerp of tmp toward dyn2[i], normalised. `bgez` tests the dot's BITS.
            const float dot = dot4(load(dyn2 + i * 16), load(tmp));
            int32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);
            if (dotBits < 0)
                store(tmp, vmulbc_x(load(tmp), qmtc2(-1.0f)));
            store(q, vmaddbc_w(vmulbc_x(load(dyn2 + i * 16), qmtc2(posWeight)), load(tmp),
                               vsubbc_x(VF00, qmtc2(posWeight))));
            const vec4f n = load(q);
            store(q, vmulq(n, vrsqrt(VF00.w, dot4(n, n))));
            std::memcpy(dyn2 + i * 16, q, 16);  // 400c7454
        }
    } else {
        std::memcpy(rootOffset, delta, 16);    // 400c7468
        for (int32_t i = 0; i < count; ++i) {  // 400c7470..90
            std::memcpy(stk0_quats + i * 16, dyn2 + i * 16, 16);
        }
    }

    std::memcpy(rootDelta, fr + 48, 16);  // 400c74ac
    if (rotWeight < 1.0f) {               // 400c74a0
        store(delta, vmulbc_xyz_x(load(rootOffset), vec4f{rotWeight, 0.0f, 0.0f, 0.0f}));
        store(fr + 48, vmulbc_xyz_x(load(rootDelta), vec4f{rotWeight, 0.0f, 0.0f, 0.0f}));
        // 400c74e0/e8 IdentityQuaternion (import, true cell 0x40032FF0)
        for (int32_t i = 0; i < count; ++i) {  // 400c74f8..98
            std::memcpy(tmp, ::IdentityQuaternion, 16);
            // 400c750c..758c: the same lerp of tmp toward stk0[i], into dyn2[i].
            const float dot = dot4(load(stk0_quats + i * 16), load(tmp));
            int32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);
            if (dotBits < 0)
                store(tmp, vmulbc_x(load(tmp), qmtc2(-1.0f)));
            store(dyn2 + i * 16, vmaddbc_w(vmulbc_x(load(stk0_quats + i * 16), qmtc2(rotWeight)), load(tmp),
                                           vsubbc_x(VF00, qmtc2(rotWeight))));
            const vec4f n = load(dyn2 + i * 16);
            store(dyn2 + i * 16, vmulq(n, vrsqrt(VF00.w, dot4(n, n))));
        }
    }

    if (outPos != nullptr) {  // 400c75a0
        store(outPos, vadd_xyz(load(outPos), load(delta)));
    }
    if (outRoot != nullptr) {  // 400c75c0
        store(outRoot, vadd_xyz(load(outRoot), load(fr + 48)));
    }
    if (quats != nullptr) {                    // 400c75dc
        for (int32_t i = 0; i < count; ++i) {  // 400c75f0..38
            uint8_t* const p = quats + i * 16;
            store(p, quat_mul(load(dyn2 + i * 16), load(p)));  // vf12 = dyn2[i] leads the vopmula
        }
    }

    ::kernel::ps2mem::resetPartition(s_part);  // 400c7644 lw sp,100(s8)
}

}  // namespace manager
