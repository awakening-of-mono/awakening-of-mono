#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector, ::YUnitVector
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x401966xx range

namespace kernel {
struct Mat4;
void iosRotMatrixY(Mat4& out, float angle);  // KERNEL 0x4000D018
void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b,
                                               const float* fallbackAxis);  // KERNEL 0x4000FEC8
}

// Exact port of computeBeamProjection (RETAIL GAMECORE 0x401A65A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40196638 -- takes the three points as arguments, returns 1 when it wrote, no near-distance exit
// UPGRADED: mods -- computeBeamProjection is hookable
//   a0 = out, a1 = the copy of `from`, a2 = from, a3 = center, t0 = toward. Projects a point on the circle of
//   radius |from - center| about `center`, turned from `from` toward `toward` by up to 20 degrees.
inline std::int32_t computeBeamProjection(float* out, float* outFrom, const std::uint8_t* from,
                                          const std::uint8_t* center, const std::uint8_t* toward) {
    AOM_MOD_HOOK(computeBeamProjection, out, outFrom, from, center, toward);
    using namespace vu0;

    const float dist = length3(vsub(load(from), load(center)));
    const vec4f centerPos = load(center);

    alignas(16) float dir1[4];  // sp+16
    alignas(16) float dir2[4];  // sp+32
    store(dir1, vmove_xyz(load(from), vsub(load(from), load(center))));
    store(dir2, vmove_xyz(load(toward), vsub(load(toward), load(center))));
    dir1[1] = 0.0f;
    dir2[1] = 0.0f;
    store(dir1, normalize3(load(dir1)));
    store(dir2, normalize3(load(dir2)));
    const float dotVal = dot3(load(dir1), load(dir2));
    if (dotVal < -0.98480767f)  // 0xBF7C1C5B
        return 0;

    alignas(16) float quat[4];  // sp+48
    ::kernel::GetDifferencialQuaternionWithNoRegularize(quat, ::ZUnitVector, dir1, ::YUnitVector);
    const vec4f conjQuat = vmulbc_xyz_x(load(quat), vsubbc_w(VF00, VF00));  // sp+64
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(dir2, mat4_mul_vec4(r0, r1, r2, VF00, load(dir2)));
    }

    alignas(16) float proj[4];  // sp+0
    store(proj, vmulbc_x(load(::ZUnitPointInv), qmtc2(dist)));
    proj[3] = 1.0f;

    const float kPi = 3.1415925f;  // 0x40490FDA
    float angle = ps2_fmul(ps2_div(ps2_fsub(kPi, ::kernel::iosGetACosfExact(dotVal)), kPi), 20.0f);
    if (dir2[0] < 0.0f)
        angle = -angle;
    alignas(16) float rotMatrix[16];  // sp+96
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMatrix),
                            ps2_fmul(angle, 0.0174532924f));  // 0x3C8EFA35
    store(proj, mat4_mul_vec4(load(rotMatrix + 0), load(rotMatrix + 4), load(rotMatrix + 8), load(rotMatrix + 12),
                              load(proj)));

    *reinterpret_cast<std::uint32_t*>(out + 1) = 0u;
    out[3] = 1.0f;
    *reinterpret_cast<std::uint32_t*>(out + 2) = 0u;
    out[0] = ps2_div(ps2_fmul(proj[0], dist), -proj[2]);
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(conjQuat, r0, r1, r2);
        store(out, mat4_mul_vec4(r0, r1, r2, VF00, load(out)));
    }
    store(out, vadd_xyz(centerPos, load(out)));
    store(outFrom, load(from));
    return 1;
}
