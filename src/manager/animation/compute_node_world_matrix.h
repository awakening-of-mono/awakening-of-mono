#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/kernel_decls.h"

namespace manager {

// Exact port of computeNodeWorldMatrix (RETAIL MANAGER 0x4023DD88), unnamed FUN_40239d58
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40239D58 -- the node quaternion is normalised in place before the matrix is built
// UPGRADED: mods -- computeNodeWorldMatrix is hookable
// Unnamed in the symbol table: 0x40239D4C..0x40239D54 is the previous function's epilogue.
inline void computeNodeWorldMatrix(int32_t nodeIdx, int32_t outMatrices, int32_t skeleton) {
    AOM_MOD_HOOK(computeNodeWorldMatrix, nodeIdx, outMatrices, skeleton);
    namespace lane = ::vu0::detail_vu0;
    const uint8_t* node = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skeleton))->nodes) +
        nodeIdx * 0x40));
    const ::manager::SkeletonNode* const skNode = reinterpret_cast<const ::manager::SkeletonNode*>(node);
    const int32_t rightChild = skNode->nextSibling;
    kernel::iosPushCurrentMatrix();
    const int32_t leftChild = skNode->firstChild;
    kernel::MultiCurrentQuaternion(skNode->baseQuat);
    {
        // The node quaternion is normalised in place (4-lane dot, vrsqrt, vmulq) after the push.
        uint8_t* const q = const_cast<uint8_t*>(node + 0x20);
        const ::vu0::vec4f v = ::vu0::load(q);
        const ::vu0::vec4f sq = ::vu0::vmul(v, v);
        const float inv = ::vu0::vrsqrt(::vu0::VF00.w, ((sq.x + sq.y) + sq.z) + sq.w);
        ::vu0::store(q, ::vu0::vmulq(v, inv));
    }

    const ::vu0::vec4f vf0 = ::vu0::VF00;
    const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
    ::vu0::vec4f vf11 = ::vu0::load(node + 0x20);
    ::vu0::vec4f acc = ::vu0::vopmula(vf11, vf12);
    vf11 = ::vu0::vmove_xyz(vf11, ::vu0::vmadd_xyz(acc, vf0, vf0));
    const ::vu0::vec4f vf10 = ::vu0::vmadd_xyz(acc, vf11, vf12);
    const ::vu0::vec4f vf13 = {lane::vuMul(vf11.x, vf10.x), lane::vuMul(vf11.y, vf10.y), lane::vuMul(vf11.z, vf10.z),
                               0.0f};
    acc = ::vu0::vopmula(vf11, vf10);
    ::vu0::vec4f vf15 = ::vu0::vmaddbc_xyz_w(acc, vf10, vf11);
    ::vu0::vec4f vf16 = ::vu0::vmsubbc_xyz_w(acc, vf10, vf11);
    acc = ::vu0::vopmula(vf13, vf12);
    ::vu0::vec4f vf17 = ::vu0::vmadd_xyz(acc, vf13, vf12);
    acc = ::vu0::vopmula(vf15, vf12);
    vf15 = ::vu0::vmove_xyz(vf15, ::vu0::vmadd_xyz(acc, vf0, vf0));
    ::vu0::vec4f vf14 = {lane::vuSub(vf12.x, vf17.x), lane::vuSub(vf12.y, vf17.y), lane::vuSub(vf12.z, vf17.z), 0.0f};
    vf17 = ::vu0::vmove_yz(vf17, vf14);
    vf14 = ::vu0::vmove_y(vf14, vf16);
    vf16 = ::vu0::vmove_y(vf16, vf15);
    vf15 = ::vu0::vmove_y(vf15, vf17);
    vf14 = ::vu0::vmove_z(vf14, vf15);
    vf15 = ::vu0::vmove_z(vf15, vf16);
    vf16 = ::vu0::vmove_z(vf16, vf17);
    kernel::Mat4 rot;
    ::vu0::store(&rot.m[0][0], vf14);
    ::vu0::store(&rot.m[1][0], vf15);
    ::vu0::store(&rot.m[2][0], vf16);
    ::vu0::store(&rot.m[3][0], vf0);

    kernel::Mat4 trans{};
    {
        const ::vu0::vec4f vf5 = ::vu0::load(node + 0x10);
        const ::vu0::vec4f vf6 = ::vu0::load(::All1Vector);
        trans.m[0][0] = lane::vuMul(vf5.x, vf6.x);
        trans.m[0][1] = lane::vuMul(vf5.y, vf6.y);
        trans.m[0][2] = lane::vuMul(vf5.z, vf6.z);
        trans.m[0][3] = 1.0f;
    }
    kernel::iosTransCurrentMatrix(trans);
    kernel::iosMulCurrentMatrixR(rot);
    kernel::Mat4 cur;
    kernel::iosGetCurrentMatrix(cur);

    ::vu0::vec4f vf24 = ::vu0::load(&cur.m[3][0]);
    ::vu0::vec4f vf25 = vf0;
    vf25.x = lane::vuSub(vf0.x, vf0.w);
    ::vu0::vec4f vf28 = ::vu0::vmulbc_xyz_x(vf24, vf25);
    vf28.w = lane::vuSub(vf28.w, vf28.w);
    {
        ::vu0::vec4i t3;
        std::memcpy(&t3, &vf0, 16);
        const ::vu0::vec4i t0 = ::vu0::load_i(&cur.m[0][0]);
        const ::vu0::vec4i t1 = ::vu0::load_i(&cur.m[1][0]);
        const ::vu0::vec4i t2 = ::vu0::load_i(&cur.m[2][0]);
        const ::vu0::vec4i t4 = ::vu0::pextlw(t1, t0);
        const ::vu0::vec4i t5 = ::vu0::pextuw(t1, t0);
        const ::vu0::vec4i t6 = ::vu0::pextlw(t3, t2);
        const ::vu0::vec4i t7 = ::vu0::pextuw(t3, t2);
        const ::vu0::vec4i r0 = ::vu0::pcpyld(t6, t4);
        const ::vu0::vec4i r1 = ::vu0::pcpyud(t4, t6);
        const ::vu0::vec4i r2 = ::vu0::pcpyld(t7, t5);
        std::memcpy(&vf24, &r0, 16);
        std::memcpy(&vf25, &r1, 16);
        ::vu0::vec4f vf26;
        std::memcpy(&vf26, &r2, 16);
        acc = ::vu0::vmulabc_x(vf24, vf28);
        acc = ::vu0::vmaddabc_y(acc, vf25, vf28);
        acc = ::vu0::vmaddabc_z(acc, vf26, vf28);
        ::vu0::vec4f vf29 = ::vu0::vmaddbc_w(acc, vf0, vf28);
        vf29.w = lane::vuAdd(lane::vuSub(vf29.w, vf29.w), vf0.w);

        uint8_t* out = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(outMatrices + nodeIdx * 0x40));
        ::vu0::store(out + 0x00, vf24);
        ::vu0::store(out + 0x10, vf25);
        ::vu0::store(out + 0x20, vf26);
        ::vu0::store(out + 0x30, vf29);
    }

    if (leftChild != -1) {
        computeNodeWorldMatrix(leftChild, outMatrices, skeleton);
    }
    kernel::iosPopCurrentMatrix();
    if (rightChild != -1) {
        computeNodeWorldMatrix(rightChild, outMatrices, skeleton);
    }
}

}  // namespace manager
