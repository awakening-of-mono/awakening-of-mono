#pragma once
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector, ::ZUnitVector
#include <cstring>
#include <cstdint>

namespace manager {

// Exact port of charrootdyn_getPlaneYFittingVector (PREVIEW MANAGER 0x4025CC38)
// UPGRADED: mods -- charrootdyn_getPlaneYFittingVector is hookable
inline void charrootdyn_getPlaneYFittingVector(vu0::vec4f* outVec, const float* plane, const vu0::vec4f* inVec) {
    AOM_MOD_HOOK(charrootdyn_getPlaneYFittingVector, outVec, plane, inVec);
    using vu0::vec4f;
    using vu0::load;
    using vu0::store;
    using vu0::vopmula;
    using vu0::vmove_yz;
    using vu0::vmove_y;
    using vu0::vmove_z;
    using vu0::vmulabc_x;
    using vu0::vmaddabc_y;
    using vu0::vmaddabc_z;
    using vu0::vmaddbc_w;
    using vu0::VF00;

    // a2/a3 relocate against the KERNEL imports YUnitVector / ZUnitVector (decoded 0x33060 / 0x33070, stale +0x10).
    vec4f quat;
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(&quat), plane, ::YUnitVector,
                                                        ::ZUnitVector);

    vec4f vf8 = load(inVec);

    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};

    vec4f vf11 = quat;

    // 0x400acc78-0x400acc80: vmr32.w vfN,vf0 — vfN.w = vf0.x = 0; xyz written-before-read.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};

    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    // 0x400accb4-0x400acccc: field-masked vmove shuffle into matrix rows.
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // 0x400accd0-0x400accdc: mat*vec; vf10.w = vf8.w (vmaddbc.xyzw.w vf10,vf0,vf8).
    ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vf10 = vmaddbc_w(ACC, VF00, vf8);
    store(outVec, vf10);
}

}  // namespace manager
