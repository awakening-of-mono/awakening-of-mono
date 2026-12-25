#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of getNthParentNodeId (PREVIEW GAMECORE 0x40205790)
// Name invented: not in the binary
// UPGRADED: mods -- getNthParentNodeId is hookable
inline uint32_t getNthParentNodeId(uint32_t count, uint8_t* work) {
    AOM_MOD_HOOK(getNthParentNodeId, count, work);
    uint32_t node = static_cast<uint32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(work)->nodeIndex);
    if (count == 0)
        return node;
    uint32_t i = 0;
    do {
        if (static_cast<int32_t>(node) < 0)
            return static_cast<uint32_t>(-2);
        // 0x402057bc / 0x402057c8: both paths load the table in a delay slot.
        const uint32_t table = reinterpret_cast<::manager::MotIkCtrlWork*>(work)->skeleton;
        if (static_cast<int32_t>(node) > 0 && (node & ::manager::kMotionOptionNode) != 0) {
            const uint32_t entry = ((node & ~::manager::kMotionOptionNode) << 6) +
                                   ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(table)->ikNodes;
            node = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(entry)->parentId);
        } else {
            const uint32_t entry = (node << 6) + ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(table)->nodes;
            node = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(entry)->parent);
        }
        ++i;
    } while (i != count);
    return node;
}

// Exact port of transformDirectionByQuaternion (PREVIEW GAMECORE 0x40205810)
// Name invented: not in the binary
// UPGRADED: mods -- transformDirectionByQuaternion is hookable
inline void transformDirectionByQuaternion(uint8_t* outVec, uint8_t* basePos, uint8_t* quat, int32_t index,
                                           uint8_t* params_t0) {
    AOM_MOD_HOOK(transformDirectionByQuaternion, outVec, basePos, quat, index, params_t0);
    using namespace vu0;
    alignas(16) float lwQuat[4];
    alignas(16) float resultVec[4];
    const int32_t charObj = static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(params_t0)->characterObj);
    ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(lwQuat), quat);

    vec4f vf4 = load(lwQuat);
    vec4f vf5 = vmul(vf4, vf4);
    vec4f vf6 = vmr32(vf4);
    vec4f vf7 = vmul(vf6, vf4);
    vf6 = vmr32(vf6);
    vec4f vf8 = vmul(vf6, vf4);
    vf6.z = vsubbc_x(VF00, vf5).z;
    vf6.z = vsubbc_y(vf6, vf5).z;
    vf6.y = vaddbc_w(vf7, vf7).y;
    vf6.x = vsubbc_y(vf8, vf8).x;
    vf6.w = vsub(VF00, VF00).w;
    vf5.w = vadd(VF00, VF00).w;
    vf6 = vmulbc_xyz_w(vf6, vf5);
    vf6.z = vaddbc_w(vf6, VF00).z;
    store(resultVec, vf6);

    if (index <= 0 || (index & ::manager::kMotionOptionNode) == 0) {
        const uint32_t table = reinterpret_cast<::manager::MotIkCtrlWork*>(params_t0)->skeleton;
        const uint32_t entry =
            (static_cast<uint32_t>(index) << 6) + ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(table)->nodes;
        vec4f v7 = load(::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(entry)->localOffset);
        const vec4f sq = vmul(v7, v7);
        v7.x = sq.x;
        v7.y = sq.y;
        v7.z = sq.z;
        vec4f acc = vmulabc_x(VF00, v7);
        acc = vmaddabc_y(acc, VF00, v7);
        v7.w = vmaddbc_z(acc, VF00, v7).w;
        const float q = vsqrt(v7.w);

        vf5 = load(resultVec);
        vf5 = vmulbc_xyz_x(vf5, qmtc2(q));
        store(resultVec, vf5);
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
        vf5 = load(resultVec);
        const vec4f scale = load(layout->scale);
        const vec4f scaled = vmul(vf5, scale);
        vf5.x = scaled.x;
        vf5.y = scaled.y;
        vf5.z = scaled.z;
        store(resultVec, vf5);
        vf5 = load(resultVec);
        vf5 = vadd_xyz(vf5, load(basePos));
        store(resultVec, vf5);
    } else {
        std::memcpy(resultVec, basePos, 16);
    }
    std::memcpy(outVec, resultVec, 16);
    *reinterpret_cast<float*>(outVec + 12) = 1.0f;
}

}  // namespace gamecore
