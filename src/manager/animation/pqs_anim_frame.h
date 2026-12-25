#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "compute_node_world_matrix.h"
#include "../motion/motion_ik_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "anim_track_desc_struct.h"

namespace manager {

// Exact port of getPosPQSAnimIntFrame (PREVIEW MANAGER 0x402387e8):
// UPGRADED: mods -- getPosPQSAnimIntFrame is hookable
inline void getPosPQSAnimIntFrame(float* out, int32_t track, int32_t frame) {
    AOM_MOD_HOOK(getPosPQSAnimIntFrame, out, track, frame);
    float* d = reinterpret_cast<float*>(static_cast<uintptr_t>(  // 400887e8 lw a3,4(a1)
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResourceNodeData>(static_cast<std::uint32_t>(track))
            ->translateKeys));
    if (!d)
        return;
    out[3] = 1.0f;
    int8_t t = static_cast<int8_t>(
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResourceNodeData>(static_cast<std::uint32_t>(track))
            ->maskedPose.translateFormat);
    if (t == 0) {
        out[0] = d[0];
        out[1] = d[1];
        out[2] = d[2];
    } else if (t == 2) {
        int16_t* p = ::kernel::ps2mem::ps2ptr<int16_t>(static_cast<std::uint32_t>(
            static_cast<int32_t>(reinterpret_cast<const ::manager::AnimQuantPosKeys*>(d)->keys) + frame * 6));
        out[0] = static_cast<float>(p[0]) * d[1] * 3.051851e-05f + d[0];
        out[1] = static_cast<float>(p[1]) * d[3] * 3.051851e-05f + d[2];
        out[2] = static_cast<float>(p[2]) * d[5] * 3.051851e-05f + d[4];
    } else {
        float* f = d + frame * 3;
        out[0] = f[0];
        out[1] = f[1];
        out[2] = f[2];
    }
}

// Exact port of getQuatPQSAnimIntFrame (PREVIEW MANAGER 0x402388f0):
// UPGRADED: mods -- getQuatPQSAnimIntFrame is hookable
inline void getQuatPQSAnimIntFrame(int32_t out, int32_t track, int32_t frame) {
    AOM_MOD_HOOK(getQuatPQSAnimIntFrame, out, track, frame);
    const ::manager::AnimObjResourceNodeData* t =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNodeData>(static_cast<uint32_t>(track));
    const int32_t motionData = static_cast<int32_t>(t->rotateKeys);  // 400888fc lw v0,8(a1)
    const uint8_t quatType = t->maskedPose.quatFormat;               // 40088900 lbu -- UNSIGNED, not lb
    if (motionData == 0)
        return;  // 40088904 beq v0,zero
    decodeAnimKeyframeQuat(
        reinterpret_cast<float*>(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(out)))), quatType,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(motionData)), frame);
}

// Exact port of IsFullFixFormat (PREVIEW MANAGER 0x402387D0):
// UPGRADED: mods -- IsFullFixFormat is hookable
inline bool IsFullFixFormat(uint32_t value) {
    AOM_MOD_HOOK(IsFullFixFormat, value);
    return (value & 0x00ffffff) == 0;
}

// Exact port of GetInitialInverseMatrix (RETAIL MANAGER 0x402373B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40237E68 -- the root node quaternion is normalised in place before the rotation
// UPGRADED: mods -- GetInitialInverseMatrix is hookable
inline void GetInitialInverseMatrix(int32_t outMatrices, int32_t skeleton) {
    AOM_MOD_HOOK(GetInitialInverseMatrix, outMatrices, skeleton);
    namespace lane = ::vu0::detail_vu0;
    float* const outMat = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(outMatrices));
    const uint8_t* const skelData = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(skeleton));
    kernel::SetCurrentQuaternion(::IdentityQuaternion);
    kernel::iosUnitCurrentMatrix();

    ::manager::SkeletonNode* const node = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        reinterpret_cast<const ::manager::SkeletonRec*>(skelData)->nodes);
    kernel::iosPushCurrentMatrix();
    const int32_t rightChild = node->nextSibling;
    const int32_t leftChild = node->firstChild;
    kernel::MultiCurrentQuaternion(node->baseQuat);
    {  // 40237430..50: written back into the skeleton's node record
        float* const q = node->baseQuat;
        const ::vu0::vec4f vf14 = ::vu0::load(q);
        ::vu0::vec4f vf15 = ::vu0::vmul(vf14, vf14);
        vf15.x = ::vu0::ps2_fadd(vf15.x, vf15.y);                   // vaddbc.x.y
        vf15.x = ::vu0::ps2_fadd(vf15.x, vf15.z);                   // vaddbc.x.z
        vf15.x = ::vu0::ps2_fadd(vf15.x, vf15.w);                   // vaddbc.x.w
        const float invLen = ::vu0::vrsqrt(::vu0::VF00.w, vf15.x);  // vrsqrt Q,vf0w,vf15x
        ::vu0::store(q, ::vu0::vmulq(vf14, invLen));                // vmulq.xyzw / sqc2
    }

    const ::vu0::vec4f vf0 = ::vu0::VF00;
    const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
    ::vu0::vec4f vf11 = ::vu0::load(node->baseQuat);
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
        const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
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

        ::vu0::store(outMat + 0, vf24);
        ::vu0::store(outMat + 4, vf25);
        ::vu0::store(outMat + 8, vf26);
        ::vu0::store(outMat + 12, vf29);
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

#include "../collision/clip_finder.h"
#include "../geometry/geometry_pointer.h"

#include "animation.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
