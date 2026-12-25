#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "nth_parent_node_id.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Exact port of getNthParentNodeWorldQuatAndPos (RETAIL GAMECORE 0x402268D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40203A80 -- character class offsets
// UPGRADED: mods -- getNthParentNodeWorldQuatAndPos is hookable
inline int32_t getNthParentNodeWorldQuatAndPos(uint8_t* outQuat, uint8_t* outPos, int32_t depth, uint8_t* ikWork) {
    AOM_MOD_HOOK(getNthParentNodeWorldQuatAndPos, outQuat, outPos, depth, ikWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) uint8_t sp[16];

    const int32_t charObj = static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->characterObj);
    int32_t node = static_cast<int32_t>(getNthParentNodeId(static_cast<uint32_t>(depth), ikWork));

    if (node == -1) {
        node = depth - 1;
        if (static_cast<int32_t>(getNthParentNodeId(static_cast<uint32_t>(node), ikWork)) < 0)
            return 0;
        if (node < 0)
            return 0;
        ::manager::CharacterClass* const cc =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
        std::memcpy(outQuat, cc->interpRootQuat, 16);
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
        std::memcpy(outPos, ps2ptr<uint8_t>(layout->posPtr.addr), 16);
        return 1;
    }

    if (ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))))
            ->baseNode == node) {
        ::manager::CharacterClass* const cc =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
        const uint32_t table = reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->skeleton;
        const uint32_t bone = (static_cast<uint32_t>(node) << 6) + ps2ptr<::manager::SkeletonRec>(table)->nodes +
                              static_cast<uint32_t>(offsetof(::manager::SkeletonNode, baseQuat));
        vec4f vf11 = load(cc->interpRootQuat);
        vec4f vf12 = load(ps2ptr<uint8_t>(bone));
        vec4f vf13 = vmul(vf11, vf12);
        vf13.x = vaddbc_y(vf13, vf13).x;
        vf13.x = vaddbc_z(vf13, vf13).x;
        vf13.w = vsubbc_x(vf13, vf13).w;
        vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
        vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
        vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
        vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
        vf13 = vadd_xyz(vf13, vf16);
        store(outQuat, vf13);
        vf14 = load(outQuat);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        vf15 = vmulq(vf14, vrsqrt(VF00.w, vf15.x));
        store(outQuat, vf15);

        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
        transformDirectionByQuaternion(outPos, ps2ptr<uint8_t>(layout->posPtr.addr), outQuat, node, ikWork);
        return 1;
    }

    if (node < 0)
        return 0;
    if (node > 0 && (node & ::manager::kMotionOptionNode) != 0)
        return 0;

    const uint32_t rec16 = static_cast<uint32_t>(node) << 4;
    vec4f vf11 = load(ps2ptr<uint8_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->localQuats + rec16));
    vec4f vf5 = VF00;
    vf5.x = vsubbc_w(VF00, VF00).x;
    vf11 = vmulbc_xyz_x(vf11, vf5);
    store(sp, vf11);

    vf11 = load(ps2ptr<uint8_t>(rec16 + reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->quats));
    vec4f vf12 = load(sp);
    vec4f vf13 = vmul(vf11, vf12);
    vf13.x = vaddbc_y(vf13, vf13).x;
    vf13.x = vaddbc_z(vf13, vf13).x;
    vf13.w = vsubbc_x(vf13, vf13).w;
    vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
    vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
    vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
    vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
    vf13 = vadd_xyz(vf13, vf16);
    store(outQuat, vf13);

    const uint32_t nodeIdx = static_cast<uint32_t>(node);
    const uint32_t table = reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->skeleton;
    vf11 = load(outQuat);
    vf12 = load(ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(table)->nodes)[nodeIdx].baseQuat);
    vf13 = vmul(vf11, vf12);
    vf13.x = vaddbc_y(vf13, vf13).x;
    vf13.x = vaddbc_z(vf13, vf13).x;
    vf13.w = vsubbc_x(vf13, vf13).w;
    vf14 = vmulbc_xyz_w(vf12, vf11);
    vf15 = vmulbc_xyz_w(vf11, vf12);
    vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
    vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
    vf13 = vadd_xyz(vf13, vf16);
    store(outQuat, vf13);
    vf14 = load(outQuat);
    vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    vf15 = vmulq(vf14, vrsqrt(VF00.w, vf15.x));
    store(outQuat, vf15);

    std::memcpy(outPos,
                ps2ptr<::kernel::Mat4>(reinterpret_cast<::manager::MotIkCtrlWork*>(ikWork)->matrices)[nodeIdx].m[3],
                16);
    return 1;
}

}  // namespace gamecore
