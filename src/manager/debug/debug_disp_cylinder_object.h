#pragma once

#include "../../kernel/math/ios_matrix.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include <cmath>
#include <cstring>

extern "C" uint32_t iosgluCreateObject(uint32_t partition);  // link/link_globals.cpp:3118

extern "C" void iosgluAddLineCylinderObject(uint32_t obj, int32_t a1, int32_t a2, float f12, float f13,
                                            float f14);  // link_globals.cpp:3124

extern "C" void glDrawGLUObj(uint32_t obj, const float* matrix, uint64_t a2, uint64_t a3);

// Exact port of DEBUG_disp_cylinder_object (RETAIL MANAGER 0x40200C30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40200C30 -- the quarter turn is 0x3FC90FDA
// UPGRADED: mods -- DEBUG_disp_cylinder_object is hookable
// a0 (position) and a1 (quaternion) arrive as host pointers widened to uint64_t.
inline void DEBUG_disp_cylinder_object(uint64_t pos, uint64_t orientQuat, uint64_t color, uint64_t mode, float axis,
                                       float radius, float length) {
    AOM_MOD_HOOK(DEBUG_disp_cylinder_object, pos, orientQuat, color, mode, axis, radius, length);
    using namespace vu0;
    // The GLU object cell is MANAGER sect 6 + 0x14 (LO16 addend at 0x40050C78).
    uint32_t* const glu = &debugCylinderGluObject();
    if (*glu == 0) {
        const uint32_t obj = iosgluCreateObject(static_cast<uint32_t>(::kernel::rootPtn));  // 40050C94
        *glu = obj;                                                                         // 40050CB0
        iosgluAddLineCylinderObject(obj, 10, 10, 1.0f, 1.0f, 2.0f);                         // 40050CBC
    }

    alignas(16)::kernel::Mat4 work;   // sp+0
    alignas(16)::kernel::Mat4 unit;   // sp+64
    alignas(16)::kernel::Mat4 scale;  // sp+128
    alignas(16)::kernel::Mat4 rot;    // sp+192; left as found when f20 > 3
    alignas(16)::kernel::Mat4 quat;   // sp+256
    ::kernel::iosUnitMatrix(unit);    // 40050CC8
    unit.m[3][2] = -1.0f;             // 40050CF0 swc1 f0,120(sp), the delay slot of the next jal
    ::kernel::iosScaleMatrix(&scale.m[0][0], radius, radius, length);  // 40050CEC

    if (axis <= 1.0f)
        ::kernel::iosRotMatrixY(rot, 0x1.921fb4p+0f);  // 0x3FC90FDA
    else if (axis <= 2.0f)
        ::kernel::iosRotMatrixX(rot, 0x1.921fb4p+0f);
    else if (axis <= 3.0f)
        ::kernel::iosUnitMatrix(rot);

    // 40050D80..40050DF0: rows of R(*a1), row 3 = *a0 with w = 1.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(orientQuat))), r0, r1, r2);
        store(&quat.m[0][0], r0);
        store(&quat.m[1][0], r1);
        store(&quat.m[2][0], r2);
        store(&quat.m[3][0], vmove_w(load(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(pos))), VF00));
    }

    // Three inlined 4x4 products (40050DF4, 40050E64, 40050ED4): each row of the second matrix
    // broadcast against the rows of the first, into sp+0.
    const ::kernel::Mat4* const lhs[3] = {&scale, &rot, &quat};
    const ::kernel::Mat4* rhs = &unit;
    for (const ::kernel::Mat4* a : lhs) {
        const vec4f a0 = load(&a->m[0][0]), a1 = load(&a->m[1][0]), a2 = load(&a->m[2][0]), a3 = load(&a->m[3][0]);
        const vec4f b0 = load(&rhs->m[0][0]), b1 = load(&rhs->m[1][0]), b2 = load(&rhs->m[2][0]),
                    b3 = load(&rhs->m[3][0]);
        store(&work.m[0][0], mat4_mul_vec4(a0, a1, a2, a3, b0));
        store(&work.m[1][0], mat4_mul_vec4(a0, a1, a2, a3, b1));
        store(&work.m[2][0], mat4_mul_vec4(a0, a1, a2, a3, b2));
        store(&work.m[3][0], mat4_mul_vec4(a0, a1, a2, a3, b3));
        rhs = &work;
    }

    glDrawGLUObj(*glu, &work.m[0][0], color, mode);  // 40050F54
}
