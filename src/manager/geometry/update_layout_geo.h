#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "layout_class_struct.h"
#include "../animation/object_animation_frame_struct.h"

// Forward declarations for updateLayoutGeo dependencies.
namespace manager {
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);

#ifndef SLCSE_DECL
#define SLCSE_DECL
void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec, int flag);
#endif
}

namespace manager {

// Exact port of getLWSDebugMode (PREVIEW MANAGER 0x40287E40)

// Exact port of updateLayoutGeo (PREVIEW MANAGER 0x40287F10)
// UPGRADED: mods -- updateLayoutGeo is hookable
inline void updateLayoutGeo(::manager::LayoutClass* layoutClass, int32_t obj, int32_t layoutType, uint8_t* layoutBase,
                            float timeScale) {
    AOM_MOD_HOOK(updateLayoutGeo, layoutClass, obj, layoutType, layoutBase, timeScale);
    ::manager::LayoutClass* const layoutClassObj = layoutClass;
    using namespace vu0;

    alignas(16) float spMat[16];  // sp+0  : 4 matrix rows
    alignas(16) float spQuat[4];  // sp+64 : ToolCoord quat out
    alignas(16) float spPos[4];   // sp+80 : ToolCoord pos out
    alignas(16) float spScl[4];   // sp+96 : scale temp

    const float f20 = timeScale;                        // mov.s f20,f12 @0x400D7F5C
    uint8_t* const frameTranslate = layoutBase + 0x10;  // addiu s3,s0,16
    uint8_t* const frameRotate = layoutBase + 0x20;     // addiu s8,s0,32

    UpdateLayoutClassPastSimpleGeometry(  // jal @0x400D7F58
        layoutClassObj);

    // +0x134/+0x13C are 4-byte PS2 pointer fields (`lw`); an 8-byte host read would carry the
    // neighbouring field in its upper word.
    float* const objPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(  // lw s7,308(s5)
        layoutClassObj->posPtr.addr));
    float* const objQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(  // lw s2,316(s5)
        layoutClassObj->quatPtr.addr));

    ::manager::LayoutClass* const objLayout =  // jal @0x400D7F68
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // bltz @0x400D7F8C and bne @0x400D7FA4; layoutType == 0 cannot carry bit 0x10000, so the
    // two tested conditions collapse to this one predicate.
    const bool toolCoord = (layoutType < 0) || ((layoutType & ::manager::kMotionOptionNode) != 0);

    float* nodeMatrix;  // the 4x4 the transform reads
    float* nodeQuat;    // the quaternion source
    if (toolCoord) {
        nodeMatrix = spMat;                                                      // daddu s4,sp,zero @0x400D7F90
        nodeQuat = spQuat;                                                       // addiu s0,sp,64    @0x400D7F70
        GetMotionNodeQuaternionPosToolCoord(spQuat, spPos, obj, layoutType, 1);  // jal @0x400D7FC8

        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(nodeQuat), vf14, vf15, vf16);  // 0x40287fd8..8034
        store(spMat + 0, vf14);
        store(spMat + 4, vf15);
        store(spMat + 8, vf16);
        vec4f vf4 = load(spPos);
        vf4 = vmove_w(vf4, VF00);
        store(spMat + 12, vf4);  // sqc2 vf4,48(v1) v1 = sp
    } else {
        nodeMatrix = &objLayout->nodeMatrices4.get()[layoutType].m[0][0];  // addu s4,a1,v1
        nodeQuat = reinterpret_cast<float*>(static_cast<uintptr_t>(        // addu s0,a0,v0
            objLayout->nodeQuats.addr + static_cast<uint32_t>(layoutType << 4)));
    }

    store(objQuat, quat_mul(load(frameRotate), load(nodeQuat)));  // 0x40288050..807c

    vec4f vf14 = load(objQuat);
    vec4f vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    store(objQuat, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));

    // 0x400D80A8: 4x4 at s4 times the vector at s3 -> s7.
    const vec4f vf8 = load(frameTranslate);
    vec4f acc = vmulabc_x(load(nodeMatrix + 0), vf8);
    acc = vmaddabc_y(acc, load(nodeMatrix + 4), vf8);
    acc = vmaddabc_z(acc, load(nodeMatrix + 8), vf8);
    const vec4f vf10 = vmaddbc_w(acc, load(nodeMatrix + 12), vf8);
    store(objPos, vf10);  // sqc2 vf10,0(s7)

    // 0x400D80D0: second GetLayoutClass, then *(class+0x90) * *(layoutBase+0x30) -> sp+96.
    ::manager::LayoutClass* const t1b =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    vec4f vf5 = load(t1b->scale);  // addiu v0,v0,144
    const vec4f vf6 =
        load(reinterpret_cast<const ::manager::ObjectAnimationFrame*>(layoutBase)->scale);  // addiu v1,s3,32
    {
        vec4f t = vmul(vf5, vf6);
        vf5 = {t.x, t.y, t.z, vf5.w};
    }  // vmul.XYZ vf5,vf5,vf6
    store(spScl, vf5);  // sqc2 vf5,0(a1)

    ::manager::SetLayoutClassScaleElem(layoutClassObj, spScl,
                                       1);  // @0x400D80F8
    UpdateLayoutClassSimpleGeometry(        // @0x400D8104
        reinterpret_cast<uint8_t*>(layoutClass), f20);
}

}  // namespace manager

#include "../animation/animation.h"
// === end transitional wrapper ===
