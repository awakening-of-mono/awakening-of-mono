#pragma once
#include "../../manager/geometry/layout_class_struct.h"
#include "../math/geom_vu0_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {

// Exact port of moveCtrlClipCollisionDirect (RETAIL GAMECORE 0x401FEE98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DFB38 -- the angle at +0x400 (preview +0x3F0) becomes degrees by one multiply by 180/pi
// UPGRADED: mods -- moveCtrlClipCollisionDirect is hookable
inline int64_t moveCtrlClipCollisionDirect(uint8_t* param0, uint8_t* param1, uint8_t* param2,
                                           ::manager::CharacterClass* angleSrc, uint8_t* quatSrc) {
    AOM_MOD_HOOK(moveCtrlClipCollisionDirect, param0, param1, param2, angleSrc, quatSrc);
    using namespace vu0;

    // sp+16: the inverse matrix, and at +64 (sp+80) the angle in degrees -- moveCtrlWallJudgeFunc reads
    // userArg+64 (401dfddc lwc1 f1,64(s0)).
    alignas(16) float invMatrix[20];
    invMatrix[16] = ps2_fmul(angleSrc->slopeLimitAngle,
                             0x1.ca5dcp+5f);  // 401feec4, 0x42652EE0

    // 401dfb84..bf8: rows of the quaternion, row 3 = the quatSrc+0x134 position with w = 1.
    vec4f r0, r1, r2;
    quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                         reinterpret_cast<const ::manager::LayoutClass*>(quatSrc)->quatPtr.addr)),
                     r0, r1, r2);  // 0x401DFB70 lw v1,316(t0)
    const vec4f p = vmove_w(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                reinterpret_cast<const ::manager::LayoutClass*>(quatSrc)->posPtr.addr)),
                            VF00);  // 0x401DFB68 lw a1,308(t0)

    // 401dfc04..74: inverse -- 3x3 transposed (pextlw/pcpyld, vf0 as the 4th row), translation -p
    // through it, w forced to 1.
    vec4f negT = vmulbc_xyz_x(p, vsubbc_w(VF00, VF00));
    negT.w = vsub(negT, negT).w;
    const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
    inv3.w = vsub(inv3, inv3).w;
    inv3.w = vadd(inv3, VF00).w;
    store(&invMatrix[0], inv0);
    store(&invMatrix[4], inv1);
    store(&invMatrix[8], inv2);
    store(&invMatrix[12], inv3);

    bool moveCtrlWallJudgeFunc(void* collisionRec, const void* wallJudgeCtx);

    // Output buffer at sp+0xa0
    alignas(16) uint8_t outBuf[0x50];  // sp+0xa0 has some space

    return ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(outBuf), reinterpret_cast<float*>(param0), reinterpret_cast<float*>(param1),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(param2)),
        nullptr,                                                              // t0 = filterCb
        nullptr,                                                              // t1 = preCb
        nullptr,                                                              // t2 = sweepCb
        reinterpret_cast<int32_t (*)(void*, void*)>(&moveCtrlWallJudgeFunc),  // t3 = recCb
        reinterpret_cast<void*>(invMatrix)                                    // 0(sp) = userArg
    );
}

}  // namespace gamecore
