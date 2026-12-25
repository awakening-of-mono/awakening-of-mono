#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include "../geometry/layout_class_struct.h"

namespace kernel {
void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis);                  // KERNEL 0x4000F990
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);  // KERNEL 0x4000F9D8
}

namespace manager {

void charrootdyn_getParentedEdgeInfo(::manager::CharacterClass* obj, const float* plane);

int32_t charrootdyn_checkParentGPPlaneDir(uint8_t* statePtr, ::manager::CharacterClass* objPtr, float scaleParam);

// Exact port of update_camera_region_geometry (RETAIL MANAGER 0x40290B80)
inline void update_camera_region_geometry(uint8_t* targetObj, uint8_t* inputObj, int32_t rangeSelector,
                                          uint8_t* nodePtr, int32_t mode) {
    using namespace vu0;

    float nodeLocalPos[4];  // sp+0x00
    float nodeScale[4];     // sp+0x10
    float baseScale[4];     // sp+0x20
    float nodeMatrix[16];   // sp+0x30
    float nodeQuat[4];      // sp+0x70
    float nodePos[4];       // sp+0x80

    // Lines 0x40290b84-0x40290bcc (retail): Load global constant from 0x403289b0
    // 40290bc0-40290bd0: two 8-byte ld/sd halves into the one sp+0x20 quadword.
    std::memcpy(
        &baseScale[2],
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::volumeShapeUnitScale + 8)), 8);
    std::memcpy(&baseScale[0],
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::volumeShapeUnitScale)),
                8);

    // Get layout for target object
    ::manager::LayoutClass* targetLayout = ::manager::GetLayoutClass(targetObj);

    // Lines 0x4028890c-0x40288928: Optional global override
    if (inputObj != nullptr) {
        ::manager::LayoutClass* inputLayout = ::manager::GetLayoutClass(inputObj);
        if (inputLayout != nullptr) {
            vec4f override = load(inputLayout->scale);
            store(&baseScale[0], override);
        }
    }

    // Lines 0x4028892c-0x40288940: Range check on mode
    if (mode >= 43 || mode < 39) {
        return;
    }

    // Lines 0x40288944-0x40288964: Component-wise multiply
    vec4f nodeVec = load(nodePtr + 16);
    store(&nodeLocalPos[0], nodeVec);

    vec4f vf5 = load(nodePtr + 48);
    vec4f vf6 = load(&baseScale[0]);
    vf5 = vmove_xyz(vf5, vmul(vf5, vf6));  // 40290c28 vmul.xyz: .w stays nodePtr[48].w
    store(&nodeScale[0], vf5);

    // Get layout pointers
    ::manager::LayoutClass* inputLayout2 = ::manager::GetLayoutClass(inputObj);
    uint8_t* targetPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(targetLayout->posPtr.addr));
    uint8_t* targetQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(targetLayout->quatPtr.addr));

    // 40290c54-40290c88: a non-negative selector without bit 0x10000 reads the cached node arrays
    // (quat s0, matrix a1); a negative one, or bit 0x10000 (bnel at 40290c64), rebuilds both on the stack.
    uint8_t* quatPtr;
    uint8_t* matrixPtr;
    if (rangeSelector >= 0 && !(rangeSelector & ::manager::kMotionOptionNode)) {
        uint8_t* nodeQuats = ::kernel::ps2mem::ps2ptr<uint8_t>(inputLayout2->nodeQuats.addr);
        uint8_t* nodeMats = ::kernel::ps2mem::ps2ptr<uint8_t>(inputLayout2->nodeMatrices4.addr);
        quatPtr = nodeQuats + (rangeSelector << 4);
        matrixPtr = nodeMats + (rangeSelector << 6);
    } else {
        quatPtr = reinterpret_cast<uint8_t*>(&nodeQuat[0]);
        GetMotionNodeQuaternionPosToolCoord(quatPtr, reinterpret_cast<float*>(&nodePos[0]), inputObj, rangeSelector, 1);

        // Lines 0x402889e8-0x40288a5c: Quaternion-to-matrix conversion
        vec4f vf11 = load(quatPtr);

        const vec4f vf0 = VF00;  // (0,0,0,1)
        vec4f vf12 = vf0;
        vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0 -> (1,1,1,keep)

        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;
        vf14 = vmove_w(vf14, vmr32(vf0));  // vmr32.w vf14,vf0 (row .w := vf0.x = 0)
        vf15 = vmove_w(vf15, vmr32(vf0));  // vmr32.w vf15,vf0
        vf16 = vmove_w(vf16, vmr32(vf0));  // vmr32.w vf16,vf0

        vec4f ACC = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(ACC, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // vmadd.xyz vf11,vf0,vf0
        vec4f vf10;
        {
            vec4f t = vmadd(ACC, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf10,vf11,vf12
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // vmul.xyz vf13,vf11,vf10

        ACC = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(ACC, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmaddbc.xyz.w vf15,vf10,vf11
        {
            vec4f t = vmsubbc_w(ACC, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // vmsubbc.xyz.w vf16,vf10,vf11

        ACC = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(ACC, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf17,vf13,vf12

        ACC = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(ACC, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmadd.xyz vf15,vf0,vf0

        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        store(&nodeMatrix[0], vf14);
        store(&nodeMatrix[4], vf15);
        store(&nodeMatrix[8], vf16);

        vec4f vf4 = load(&nodePos[0]);
        vf4 = vmove_w(vf4, vf0);  // vmove.w vf4,vf0 (only .w set)
        store(&nodeMatrix[12], vf4);

        matrixPtr = reinterpret_cast<uint8_t*>(&nodeMatrix[0]);
    }

    // Lines 0x40288a60-0x40288a90: Quaternion multiply
    vec4f vf11_quat = load(quatPtr);
    vec4f vf12_node = load(nodePtr + 32);

    vec4f vf13 = vmul(vf11_quat, vf12_node);  // 40290d30 4bec5b6a vmul.xyzw vf13,vf11,vf12
    vf13.x = vf13.x + vf13.y;                 // 40290d34 4b0d6b41 vaddbc.x.y vf13,vf13,vf13
    vf13.x = vf13.x + vf13.z;                 // 40290d38 4b0d6b42 vaddbc.x.z vf13,vf13,vf13
    vf13.w = vf13.w - vf13.x;                 // 40290d3c 4a2d6b44 vsubbc.w.x vf13,vf13,vf13

    // .xyz-masked broadcasts of the opposite quaternion's .w
    vec4f vf14 = {vf12_node.x * vf11_quat.w, vf12_node.y * vf11_quat.w, vf12_node.z * vf11_quat.w,
                  0.0f};  // 40290d40 vmulbc.xyz.w vf14,vf12,vf11
    vec4f vf15 = {vf11_quat.x * vf12_node.w, vf11_quat.y * vf12_node.w, vf11_quat.z * vf12_node.w,
                  0.0f};  // 40290d44 vmulbc.xyz.w vf15,vf11,vf12

    // vopmula + vopmsub (cross product)
    vec4f ACC_cross = vopmula(vf12_node, vf11_quat);        // 40290d48 vopmula.xyz
    vec4f vf16 = vopmsub(ACC_cross, vf11_quat, vf12_node);  // 40290d4c vopmsub.xyz

    // Combine — .xyz masks, vf13.w PRESERVED
    vf13.x = vf14.x + vf15.x;  // 40290d50 4bcf7368 vadd.xyz vf13,vf14,vf15
    vf13.y = vf14.y + vf15.y;
    vf13.z = vf14.z + vf15.z;
    vf13.x = vf13.x + vf16.x;  // 40290d54 4bd06b68 vadd.xyz vf13,vf13,vf16
    vf13.y = vf13.y + vf16.y;
    vf13.z = vf13.z + vf16.z;

    store(targetQuat, vf13);  // 40290d58 sqc2 vf13,0(s1)

    // Normalize quaternion — the 4-lane sum of squares accumulates into lane .x ONLY.
    vec4f vf14_quat = load(targetQuat);          // 40290d5c lqc2 vf14,0(s1)
    vec4f vf15_sq = vmul(vf14_quat, vf14_quat);  // 40290d60 vmul.xyzw vf15,vf14,vf14

    vf15_sq.x = vf15_sq.x + vf15_sq.y;  // 40290d64 4b0f7bc1 vaddbc.x.y vf15,vf15,vf15
    vf15_sq.x = vf15_sq.x + vf15_sq.z;  // 40290d68 4b0f7bc2 vaddbc.x.z vf15,vf15,vf15
    vf15_sq.x = vf15_sq.x + vf15_sq.w;  // 40290d6c 4b0f7bc3 vaddbc.x.w vf15,vf15,vf15

    // vrsqrt Q, vf0.w, vf15.x
    float Q = vrsqrt(VF00.w, qmfc2_x(vf15_sq));
    // vwaitq (no-op in C++)
    // vmulq vf15, vf14, Q
    vec4f vf15_norm = vmulq(vf14_quat, Q);

    store(targetQuat, vf15_norm);

    // Lines 0x40288ab8-0x40288adc: Mat4×Vec4 multiply
    vec4f vf8_input = load(&nodeLocalPos[0]);

    vec4f vf14_row0 = load(matrixPtr);
    vec4f vf15_row1 = load(matrixPtr + 16);
    vec4f vf16_row2 = load(matrixPtr + 32);
    vec4f vf17_row3 = load(matrixPtr + 48);

    vec4f ACC_mat = vmulabc_x(vf14_row0, vf8_input);
    ACC_mat = vmaddabc_y(ACC_mat, vf15_row1, vf8_input);
    ACC_mat = vmaddabc_z(ACC_mat, vf16_row2, vf8_input);
    vec4f vf10_result = vmaddbc_w(ACC_mat, vf17_row3, vf8_input);

    store(targetPos, vf10_result);

    // Lines 0x40288ae0-0x40288ae4: Copy sp+16 to target+144
    vec4f final = load(&nodeScale[0]);
    store(targetLayout->scale, final);
}

}  // namespace manager

#include "../geometry/layout_class_geometry_includes.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
