#pragma once

// Exact port of nico_execHorseCloth (PREVIEW GAMECORE 0x40156038)

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "../render/z_clip_transform.h"
#include "../effects/arrow_water.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

inline void nico_execHorseCloth(int32_t obj, int32_t targetParam, float dt, float param2) {
    using namespace vu0;
    using namespace kernel;

    // Get layout class object
    ::manager::LayoutClass* const layoutObjIntObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* layoutObjInt = reinterpret_cast<uint8_t*>(layoutObjIntObj);
    ::manager::LayoutClass* layoutObj = layoutObjIntObj;

    // Constants from the disassembly
    const float zero = 0.0f;
    const float c1 = __builtin_bit_cast(float, 0x3d23d708);  // 0x401560ac: lui/ori -> f21
    const float c2 = __builtin_bit_cast(float, 0x3d4ccccc);  // 0x401560a4: lui/ori -> f14
    const float c3 = __builtin_bit_cast(float, 0xbda3d708);  // 0x40156144: lui/ori -> f13
    const float c4 = __builtin_bit_cast(float, 0x3d463f13);  // 0x401561f0: lui/ori
    const float c5 = __builtin_bit_cast(float, 0x3e6b851e);  // 0x40156204: lui/ori -> f13
    const float c6 = __builtin_bit_cast(float, 0x3ddf06f5);  // 0x401562b0: lui/ori -> f0

    alignas(16) HorseClothClipFrame frame;
    uint8_t* const mat1 = reinterpret_cast<uint8_t*>(&frame.frame0);
    uint8_t* const mat1Out = reinterpret_cast<uint8_t*>(&frame.frame0Inv);
    uint8_t* const mat2 = reinterpret_cast<uint8_t*>(&frame.frame1);
    uint8_t* const mat2Out = reinterpret_cast<uint8_t*>(&frame.frame1Inv);
    uint8_t* const mat3 = reinterpret_cast<uint8_t*>(&frame.frame2);
    uint8_t* const mat3Out = reinterpret_cast<uint8_t*>(&frame.frame2Inv);
    float* const thresh0 = &frame.radiusSq[0];
    float* const thresh1 = &frame.radiusSq[1];
    float* const thresh2 = &frame.radiusSq[2];

    const ::kernel::Mat4& src1 = layoutObj->nodeMatrices2.get()[23];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(mat1), src1, zero, c1, c2);
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(mat1),
                                    *reinterpret_cast<const ::kernel::Mat4*>(mat1),
                                    2816);  // 401560b4 24060b00 addiu a2,zero,2816

    // VU0 matrix transpose #1 (0x401560c4-0x4015613c)
    {
        vec4f vf24 = load(mat1 + 48);
        vec4f vf25;
        vf25.x = -1.0f;  // vsubbc.x.w vf25,vf0,vf0 → vf25.x = vf0.x - vf0.w = 0.0 - 1.0
        vec4f vf28 = vmulbc_x(vf24, vf25);
        vf28.w = 0.0f;

        // Transpose via parallel extract pattern
        vec4f r0 = load(mat1 + 0);
        vec4f r1 = load(mat1 + 16);
        vec4f r2 = load(mat1 + 32);
        vec4f vf0_val = VF00;

        // The pextlw/pextuw/pcpyld/pcpyud sequence rearranges to column-major
        vec4f c0 = {r0.x, r1.x, r2.x, vf0_val.x};
        vec4f c1_vec = {r0.y, r1.y, r2.y, vf0_val.y};
        vec4f c2_vec = {r0.z, r1.z, r2.z, vf0_val.z};

        // Matrix multiply
        vec4f acc = vmulabc_x(c0, vf28);
        acc = vmaddabc_y(acc, c1_vec, vf28);
        acc = vmaddabc_z(acc, c2_vec, vf28);
        vec4f vf29 = vmaddbc_w(acc, vf0_val, vf28);
        vf29.w = 1.0f;

        store(mat1Out + 0, c0);
        store(mat1Out + 16, c1_vec);
        store(mat1Out + 32, c2_vec);
        store(mat1Out + 48, vf29);
    }

    *thresh0 = c1;

    const ::kernel::Mat4& src2 = layoutObj->nodeMatrices2.get()[22];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(mat2), src2, zero, c3, zero);
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(mat2),
                                    *reinterpret_cast<const ::kernel::Mat4*>(mat2),
                                    3840);  // 40156174 24060f00 addiu a2,zero,3840

    // VU0 matrix transpose #2 (0x40156178-0x401561f0)
    {
        vec4f vf24 = load(mat2 + 48);
        vec4f vf25;
        vf25.x = -1.0f;
        vf25.y = vf25.z = vf25.w = 0.0f;
        vec4f vf28 = vmulbc_x(vf24, vf25);
        vf28.w = 0.0f;

        vec4f r0 = load(mat2 + 0);
        vec4f r1 = load(mat2 + 16);
        vec4f r2 = load(mat2 + 32);
        vec4f vf0_val = VF00;

        vec4f c0 = {r0.x, r1.x, r2.x, vf0_val.x};
        vec4f c1_vec = {r0.y, r1.y, r2.y, vf0_val.y};
        vec4f c2_vec = {r0.z, r1.z, r2.z, vf0_val.z};

        vec4f acc = vmulabc_x(c0, vf28);
        acc = vmaddabc_y(acc, c1_vec, vf28);
        acc = vmaddabc_z(acc, c2_vec, vf28);
        vec4f vf29 = vmaddbc_w(acc, vf0_val, vf28);
        vf29.w = 1.0f;

        store(mat2Out + 0, c0);
        store(mat2Out + 16, c1_vec);
        store(mat2Out + 32, c2_vec);
        store(mat2Out + 48, vf29);
    }

    *thresh1 = c4;
    const ::kernel::Mat4& src3 = layoutObj->nodeMatrices2.get()[1];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(mat3), src3, zero, c5, zero);
    // 40156234 `addiu a2,zero,-3072` sign-extends: the angle is negative.
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(mat3),
                                    *reinterpret_cast<const ::kernel::Mat4*>(mat3), -3072);

    // VU0 matrix transpose #3 (0x40156238-0x401562c8)
    {
        vec4f vf24 = load(mat3 + 48);
        vec4f vf25;
        vf25.x = -1.0f;
        vf25.y = vf25.z = vf25.w = 0.0f;
        vec4f vf28 = vmulbc_x(vf24, vf25);
        vf28.w = 0.0f;

        vec4f r0 = load(mat3 + 0);
        vec4f r1 = load(mat3 + 16);
        vec4f r2 = load(mat3 + 32);
        vec4f vf0_val = VF00;

        vec4f c0 = {r0.x, r1.x, r2.x, vf0_val.x};
        vec4f c1_vec = {r0.y, r1.y, r2.y, vf0_val.y};
        vec4f c2_vec = {r0.z, r1.z, r2.z, vf0_val.z};

        vec4f acc = vmulabc_x(c0, vf28);
        acc = vmaddabc_y(acc, c1_vec, vf28);
        acc = vmaddabc_z(acc, c2_vec, vf28);
        vec4f vf29 = vmaddbc_w(acc, vf0_val, vf28);
        vf29.w = 1.0f;

        store(mat3Out + 0, c0);
        store(mat3Out + 16, c1_vec);
        store(mat3Out + 32, c2_vec);
        store(mat3Out + 48, vf29);
    }

    // 401562b0/b4/b8 build 0x3ddf06f5 in f0 and 401562c0 e7a00188 swc1 f0,392(sp) stores it.
    *thresh2 = c6;

    ::manager::ClothWork* const clothNodePtr = layoutObj->clothWork.get();
    // 401562c8 84530004 `lh s3,4(v0)` -- signed halfword.
    const int16_t clothCount = clothNodePtr->chainCount;

    if (clothCount <= 0)
        return;  // 401562cc blez s3,0x40156344

    // 401562d0 8c500000 -> op=0x23 rs=2(v0) rt=16(s0) imm=0, i.e. `lw s0,0(v0)`.  It sits in
    // blez's delay slot so it also executes on the taken arm, but that arm returns without
    // reading s0, so ordering it after the early-out is observationally identical.
    uint8_t* const clothArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(clothNodePtr->chains.addr));

    // Loop over cloth entries (0x401562d4-0x40156340)
    uint8_t* currentCloth = clothArray;
    for (int32_t i = 0; i < clothCount; i++) {
        uint32_t cbToken;
        uint8_t* arg8;

        if (i < 2) {
            cbToken = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::updateParticleWithFrustumClip);  // updateParticleWithFrustumClip
            arg8 = reinterpret_cast<uint8_t*>(&frame);
        } else {
            cbToken = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::transformGridAndClampOffsets);  // transformGridAndClampOffsets
            arg8 = nullptr;                                                            // 40156334 daddu t0,zero,zero
        }

        ::manager::getClothDynamics(dt, param2, currentCloth, layoutObjInt, targetParam, cbToken, arg8);

        currentCloth += 144;  // Cloth entry stride: 0x90 bytes
    }
}

}  // namespace gamecore
