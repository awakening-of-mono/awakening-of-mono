#pragma once
#include "ios_math_constants.h"
#include "../kernel_decls.h"

namespace kernel {
// Exact port of CopyMultiQuaternion (PREVIEW KERNEL 0x40010018) — the REAL body.
// UPGRADED: mods -- CopyMultiQuaternion is hookable
inline void CopyMultiQuaternion(float* dst, const float* src, int32_t count) {
    AOM_MOD_HOOK(CopyMultiQuaternion, dst, src, count);
    for (int32_t i = 0; i < count; ++i) {  // sll/addiu/slt/bne loop
        dst[i * 4 + 0] = src[i * 4 + 0];   // lq v0,0(src+i*16); sq v0,0(dst+i*16)
        dst[i * 4 + 1] = src[i * 4 + 1];
        dst[i * 4 + 2] = src[i * 4 + 2];
        dst[i * 4 + 3] = src[i * 4 + 3];
    }
}

// Exact port of DivQuaternion (PREVIEW KERNEL 0x4000FA40)
// UPGRADED: mods -- DivQuaternion is hookable
inline void DivQuaternion(float* out, const float* a, const float* b) {
    AOM_MOD_HOOK(DivQuaternion, out, a, b);
    // conj(b) -- 4000fa48/4c: xyz * -1, w untouched
    const float cx = b[0] * -1.0f, cy = b[1] * -1.0f, cz = b[2] * -1.0f, cw = b[3];
    const float ax = a[0], ay = a[1], az = a[2], aw = a[3];
    // 4000fa5c..68: w = cb.w*a.w - ((cb.x*a.x + cb.y*a.y) + cb.z*a.z)
    const float w = cw * aw - ((cx * ax + cy * ay) + cz * az);
    // 4000fa6c..80: xyz = (a*cb.w + cb*a.w) + (a x cb)
    out[0] = (ax * cw + cx * aw) + (ay * cz - cy * az);
    out[1] = (ay * cw + cy * aw) + (az * cx - cz * ax);
    out[2] = (az * cw + cz * aw) + (ax * cy - cx * ay);
    out[3] = w;
}

// Exact port of GetCurrentQuaternion (PREVIEW KERNEL 0x4000F4D8).
// UPGRADED: mods -- GetCurrentQuaternion is hookable
inline float* GetCurrentQuaternion() {
    AOM_MOD_HOOK(GetCurrentQuaternion);
    return getQuatState().stack[getQuatState().stackPtr];
}

// Exact port of GetDifferencialQuaternionWithNoRegularize (RETAIL KERNEL 0x4000DD38)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000FEC8 -- half-angle form over sqrt(1+dot), a zero cross product on the far side falls back to the axis, and the result is renormalised
// UPGRADED: mods -- GetDifferencialQuaternionWithNoRegularize is hookable
inline void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b,
                                                      const float* fallbackAxis) {
    AOM_MOD_HOOK(GetDifferencialQuaternionWithNoRegularize, out, a, b, fallbackAxis);
    using namespace ::vu0;
    using detail_vu0::vuAdd;
    using detail_vu0::vuMul;
    const float dot = dot3(load(a), load(b));
    if (1.0f <= dot) {
        store(out, VF00);
        return;
    }
    alignas(16) float n[4];
    if (dot <= -1.0f) {
        store(n, normalize3(load(fallbackAxis)));
        const float w = ps2_sqrt(0.0f);
        const float s = ps2_sqrt(1.0f);
        store(out, vmulbc_x(load(n), qmtc2(s)));
        out[3] = w;
        return;
    }
    alignas(16) float c[4];  // sp+0
    store(c, cross3(load(a), load(b)));
    if (dot < 0.0f) {
        const float len2 = vuAdd(vuAdd(vuMul(c[0], c[0]), vuMul(c[1], c[1])), vuMul(c[2], c[2]));
        if (len2 == 0.0f) {
            store(n, normalize3(load(fallbackAxis)));
            const float w = ps2_sqrt(0.0f);
            const float s = ps2_sqrt(1.0f);
            store(out, vmulbc_x(load(n), qmtc2(s)));
            out[3] = w;
            return;
        }
    }
    const float r = ps2_sqrt(ps2_fadd(dot, 1.0f));
    const float k = 0x1.6a09e6p-1f;  // 0x3F3504F3
    store(out, vmulbc_xyz_x(load(c), qmtc2(ps2_div(k, r))));
    out[3] = ps2_fmul(r, k);
    const vec4f q = load(out);
    const float sum = vuAdd(vuAdd(vuAdd(vuMul(q.x, q.x), vuMul(q.y, q.y)), vuMul(q.z, q.z)), vuMul(q.w, q.w));
    store(out, vmulq(q, vrsqrt(VF00.w, sum)));
}

// Exact port of GetEulerXYZFromQuaternion (PREVIEW KERNEL 0x4000EA00):
// UPGRADED: mods -- GetEulerXYZFromQuaternion is hookable
inline void GetEulerXYZFromQuaternion(float* euler, const float* q) {
    AOM_MOD_HOOK(GetEulerXYZFromQuaternion, euler, q);
    using namespace ::vu0;
    alignas(16) float zAxis[4];
    alignas(16) float stab[4];
    alignas(16) float accq[4];
    alignas(16) float rot[4];
    store(zAxis, quat_axis_z(load(q)));
    vec4f xAxis;
    {
        const vec4f vf4 = load(q);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        const vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        const vec4f vf8 = vmul(vf6, vf4);
        vf6.x = vsubbc_z(vf7, vf7).x;
        vf6.y = vaddbc_x(VF00, vf6).y;
        vf6.x = vsubbc_y(VF00, vf5).x;
        vf6.x = vsubbc_z(vf6, vf5).x;
        vf6.z = vaddbc_w(vf8, vf8).z;
        vf6.w = vsub(vf6, vf6).w;
        vf6.w = vsub(VF00, VF00).w;
        vf5.w = vadd(VF00, VF00).w;
        vf6 = vmulbc_xyz_w(vf6, vf5);
        vf6.x = vaddbc_w(vf6, VF00).x;
        xAxis = vf6;
    }
    iosGetStabYZVector(stab, zAxis);
    euler[0] = -iosGetATan2fExact(stab[1], stab[2]);  // 4000ead0: stored in the asin call's delay slot
    const float angleY = iosGetASinfExact(zAxis[0]);
    const float angleX = euler[0];
    euler[1] = angleY;

    store(accq, VF00);
    bool applied = false;
    auto undoAxis = [&](float angle, const float* axis) {
        const int32_t ticks = ps2_cvt_w_s(ps2_div(ps2_fmul(angle, 0x1.0p+15f), 0x1.921fb4p+1f));
        const int16_t fixedAngle =
            static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(ticks) << 16)) >> 16);
        SetQuaternionByAxisRotateVWithNoRegularize(rot, fixedAngle, axis);
        const vec4f vf11 = load(accq);
        const vec4f vf12 = load(rot);
        vec4f vf13 = vmul(vf11, vf12);
        vf13.x = vaddbc_y(vf13, vf13).x;
        vf13.x = vaddbc_z(vf13, vf13).x;
        vf13.w = vsubbc_x(vf13, vf13).w;
        const vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
        const vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
        const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
        vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
        store(accq, vadd_xyz(vf13, vf16));
        applied = true;
    };
    // 4000eaf4 / 4000eb80: the relocations name XUnitVector then YUnitVector.
    if (angleX != 0.0f)
        undoAxis(angleX, ::XUnitVector);
    if (angleY != 0.0f)
        undoAxis(angleY, ::YUnitVector);

    if (applied) {
        const vec4f vf14 = load(accq);
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(accq, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
    }
    store(accq, vmulbc_xyz_x(load(accq), vsubbc_w(VF00, VF00)));  // vsubbc.x.w: x = -1

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(accq), vf14, vf15, vf16);
    vec4f acc = vmulabc_x(vf14, xAxis);
    acc = vmaddabc_y(acc, vf15, xAxis);
    acc = vmaddabc_z(acc, vf16, xAxis);
    xAxis = vmaddbc_w(acc, VF00, xAxis);
    const float angleZ = iosGetATan2fExact(xAxis.y, xAxis.x);
    euler[3] = 0.0f;
    euler[2] = angleZ;
}

// Exact port of GetEulerYXZFromQuaternion (PREVIEW KERNEL 0x4000E3E0):
inline void GetEulerYXZFromQuaternion(float* euler, const float* q) {
    using namespace ::vu0;
    alignas(16) float zAxis[4];
    alignas(16) float stab[4];
    alignas(16) float accq[4];
    alignas(16) float rot[4];
    store(zAxis, quat_axis_z(load(q)));
    vec4f yAxis = quat_axis_y(load(q));
    iosGetStabXZVector(stab, zAxis);
    euler[1] = iosGetATan2fExact(stab[0], stab[2]);
    const float angleX = -iosGetASinfExact(zAxis[1]);
    const float angleY = euler[1];
    euler[0] = angleX;

    store(accq, VF00);
    bool applied = false;
    auto undoAxis = [&](float angle, const float* axis) {
        const int32_t ticks = ps2_cvt_w_s(ps2_div(ps2_fmul(angle, 0x1.0p+15f), 0x1.921fb4p+1f));
        const int16_t fixedAngle =
            static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(ticks) << 16)) >> 16);
        SetQuaternionByAxisRotateVWithNoRegularize(rot, fixedAngle, axis);
        const vec4f vf11 = load(accq);
        const vec4f vf12 = load(rot);
        vec4f vf13 = vmul(vf11, vf12);
        vf13.x = vaddbc_y(vf13, vf13).x;
        vf13.x = vaddbc_z(vf13, vf13).x;
        vf13.w = vsubbc_x(vf13, vf13).w;
        const vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
        const vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
        const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
        vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
        store(accq, vadd_xyz(vf13, vf16));
        applied = true;
    };
    // 4000e4c4 / 4000e550: the relocations name YUnitVector then XUnitVector.
    if (angleY != 0.0f)
        undoAxis(angleY, ::YUnitVector);
    if (angleX != 0.0f)
        undoAxis(angleX, ::XUnitVector);

    if (applied) {
        const vec4f vf14 = load(accq);
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(accq, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
    }
    store(accq, vmulbc_xyz_x(load(accq), vsubbc_w(VF00, VF00)));  // vsubbc.x.w: x = -1

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(accq), vf14, vf15, vf16);
    vec4f acc = vmulabc_x(vf14, yAxis);
    acc = vmaddabc_y(acc, vf15, yAxis);
    acc = vmaddabc_z(acc, vf16, yAxis);
    yAxis = vmaddbc_w(acc, VF00, yAxis);
    const float f0 = iosGetATan2fExact(yAxis.x, yAxis.y);
    euler[3] = 0.0f;
    euler[2] = -f0;
}

// Exact port of GetEulerYXZFromQuaternionZHalfPI (PREVIEW KERNEL 0x40010398)
// UPGRADED: mods -- GetEulerYXZFromQuaternionZHalfPI is hookable
inline void GetEulerYXZFromQuaternionZHalfPI(float* euler, const float* q) {
    AOM_MOD_HOOK(GetEulerYXZFromQuaternionZHalfPI, euler, q);
    constexpr float kPi = 0x1.921fb4p+1f;      // 0x40490FDA
    constexpr float kHalfPi = 0x1.921fb4p+0f;  // 0x3FC90FDA
    GetEulerYXZFromQuaternion(euler, q);
    const float z = euler[2];  // 400103ac, read once and never reloaded
    if (z < 0.0f) {
        if (!(z < -kHalfPi))
            return;
    } else {
        if (!(kHalfPi < z))
            return;
    }
    const float y = euler[1];
    euler[1] = (y < 0.0f) ? (y + kPi) : (y - kPi);
    const float x = euler[0];
    euler[0] = (0.0f < x) ? (kPi - x) : (-kPi - x);
    euler[2] = (0.0f < z) ? (z - kPi) : (z + kPi);
}

// Exact port of GetEulerZXYFromQuaternion (PREVIEW KERNEL 0x4000E6F0):
// UPGRADED: mods -- GetEulerZXYFromQuaternion is hookable
inline void GetEulerZXYFromQuaternion(float* euler, const float* q) {
    AOM_MOD_HOOK(GetEulerZXYFromQuaternion, euler, q);
    using namespace ::vu0;
    alignas(16) float yAxis[4];
    alignas(16) float stab[4];
    alignas(16) float accq[4];
    alignas(16) float rot[4];
    store(yAxis, quat_axis_y(load(q)));
    vec4f zAxis = quat_axis_z(load(q));
    iosGetStabXYVector(stab, yAxis);
    euler[2] = iosGetATan2fExact(-stab[0], stab[1]);
    const float angleX = iosGetASinfExact(yAxis[2]);
    const float angleZ = euler[2];
    euler[0] = angleX;

    store(accq, VF00);
    bool applied = false;
    auto undoAxis = [&](float angle, const float* axis) {
        const int32_t ticks = ps2_cvt_w_s(ps2_div(ps2_fmul(angle, 0x1.0p+15f), 0x1.921fb4p+1f));
        const int16_t fixedAngle =
            static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(ticks) << 16)) >> 16);
        SetQuaternionByAxisRotateVWithNoRegularize(rot, fixedAngle, axis);
        const vec4f vf11 = load(accq);
        const vec4f vf12 = load(rot);
        vec4f vf13 = vmul(vf11, vf12);
        vf13.x = vaddbc_y(vf13, vf13).x;
        vf13.x = vaddbc_z(vf13, vf13).x;
        vf13.w = vsubbc_x(vf13, vf13).w;
        const vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
        const vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
        const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
        vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
        store(accq, vadd_xyz(vf13, vf16));
        applied = true;
    };
    // 4000e7d8 / 4000e864: the relocations name ZUnitVector then XUnitVector.
    if (angleZ != 0.0f)
        undoAxis(angleZ, ::ZUnitVector);
    if (angleX != 0.0f)
        undoAxis(angleX, ::XUnitVector);

    if (applied) {
        const vec4f vf14 = load(accq);
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(accq, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
    }
    store(accq, vmulbc_xyz_x(load(accq), vsubbc_w(VF00, VF00)));  // vsubbc.x.w: x = -1

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(accq), vf14, vf15, vf16);
    vec4f acc = vmulabc_x(vf14, zAxis);
    acc = vmaddabc_y(acc, vf15, zAxis);
    acc = vmaddabc_z(acc, vf16, zAxis);
    zAxis = vmaddbc_w(acc, VF00, zAxis);
    const float angleY = iosGetATan2fExact(zAxis.x, zAxis.z);
    euler[3] = 0.0f;
    euler[1] = angleY;
}

// Exact port of GetInverseMatrixFromQuaternionPos (PREVIEW KERNEL 0x4000FA90):
// UPGRADED: mods -- GetInverseMatrixFromQuaternionPos is hookable
inline void GetInverseMatrixFromQuaternionPos(float* mat, const float* q, const float* pos) {
    AOM_MOD_HOOK(GetInverseMatrixFromQuaternionPos, mat, q, pos);
    const float x = q[0], y = q[1], z = q[2], w = q[3];

    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, yz = y * z, zx = z * x;
    const float xw = x * w, yw = y * w, zw = z * w;
    float s[16];
    s[0] = 1.0f - (2.0f * zz + 2.0f * yy);
    s[1] = 2.0f * xy - 2.0f * zw;
    s[2] = 2.0f * zx + 2.0f * yw;
    s[3] = 0.0f;
    s[4] = 2.0f * xy + 2.0f * zw;
    s[5] = 1.0f - (2.0f * xx + 2.0f * zz);
    s[6] = 2.0f * yz - 2.0f * xw;
    s[7] = 0.0f;
    s[8] = 2.0f * zx - 2.0f * yw;
    s[9] = 2.0f * yz + 2.0f * xw;
    s[10] = 1.0f - (2.0f * yy + 2.0f * xx);
    s[11] = 0.0f;
    s[12] = pos[0];
    s[13] = pos[1];
    s[14] = pos[2];
    s[15] = 1.0f;  // vmove.w vf4,vf0 -- vf0.w is 1

    // stage (2) -- iosInverseMatrix (KERNEL 0x4000CA08), inlined from its port verbatim.
    float r[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = s[j * 4 + i];  // the pextlw/pextuw/pcpyld/pcpyud transpose
    const float tx = s[12], ty = s[13], tz = s[14];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            mat[i * 4 + j] = r[i][j];
    mat[3] = 0.0f;
    mat[7] = 0.0f;
    mat[11] = 0.0f;  // `vsub.xyz vf1,vf1,vf1` @0x4000CA1C
    mat[12] = -(r[0][0] * tx + r[1][0] * ty + r[2][0] * tz);
    mat[13] = -(r[0][1] * tx + r[1][1] * ty + r[2][1] * tz);
    mat[14] = -(r[0][2] * tx + r[1][2] * ty + r[2][2] * tz);
    mat[15] = s[15];  // 0x4000CA6C sqc2 vf1 -- w passes through
}

// Exact port of GetLastQuaternion (PREVIEW KERNEL 0x4000F4F8).
// UPGRADED: mods -- GetLastQuaternion is hookable
inline float* GetLastQuaternion() {
    AOM_MOD_HOOK(GetLastQuaternion);
    QuatState& s = getQuatState();
    if (s.stackPtr == 0)
        return nullptr;  // see MODEL GAP above
    return s.stack[s.stackPtr - 1];
}

// Exact port of GetLimitationQuaternion (PREVIEW KERNEL 0x400108F0)
// UPGRADED: mods -- GetLimitationQuaternion is hookable
//   Returns 0 when q is copied through, 1 when it is clamped (0x40010918 / 0x400109CC).
//   The clamped axis is q.xyz * vrsqrt with no zero test, so a zero axis yields (0,0,0,cos).
// UNRECOVERABLE: the position of `maxAngle` relative to the two pointers.  a0 = out and a1 = q
//   are GPRs while maxAngle arrives in f12; PS2 EABI draws the two pools
//   independently, so every interleaving emits the same PS2 code.  CHOICE: out first, angle
//   last -- it matches the sibling GetLimitationQuaternionWithBaseAxis (0x4000F090) and the
//   out-first convention of every other out-param entry in this header.
inline int GetLimitationQuaternion(float* out, const float* q, float maxAngle) {
    AOM_MOD_HOOK(GetLimitationQuaternion, out, q, maxAngle);
    const float half = iosGetACosfExact(q[3]);       // 0x40010910 jal 0x400113B0
    const float full = ::vu0::ps2_fadd(half, half);  // 0x4001091C add.s
    const bool clamp = (full < 0.0f) ? (maxAngle < -full) : (maxAngle < full);
    if (!clamp) {
        std::memcpy(out, q, 16);  // 0x400109D8 sq v1,0(s0)
        return 0;
    }
    const float h = (full < 0.0f) ? ::vu0::ps2_fmul(-maxAngle, 0.5f) : ::vu0::ps2_fmul(maxAngle, 0.5f);
    alignas(16) float sc[4];
    iosGetSinCosf(sc, h);                                  // 0x40010984 jal 0x40010DD8 -> {cos, sin}
    ::vu0::store(out, ::vu0::normalize3(::vu0::load(q)));  // 0x4001098C..0x400109AC
    ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(sc[1])));  // 0x400109C0
    out[3] = sc[0];                                                                 // 0x400109D4 swc1 f1,12(s0)
    return 1;
}

// Exact port of GetLimitationQuaternionWithBaseAxis (RETAIL KERNEL 0x4000ED98)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000F090 -- the swing is a GetDifferencialQuaternionWithNoRegularize call (preview inlined an older copy)
// UPGRADED: mods -- GetLimitationQuaternionWithBaseAxis is hookable
// UNRECOVERABLE: where `maxAngle` sits among the three pointers. a0 = out (`sq v0,0(s3)`), a1 = q,
//   a2 = axis are GPRs and maxAngle arrives in f12 (`mov.s f20,f12` at 0x4000EDB8); PS2 EABI draws
//   the two pools independently. CHOICE: angle last, as GetLimitationQuaternion's declaration.
inline void GetLimitationQuaternionWithBaseAxis(float* out, const float* q, const float* axis, float maxAngle) {
    AOM_MOD_HOOK(GetLimitationQuaternionWithBaseAxis, out, q, axis, maxAngle);
    using namespace ::vu0;
    alignas(16) float rotAxis[4];  // sp+64
    alignas(16) float diff[4];     // sp+80
    alignas(16) float up[4];       // sp+96
    alignas(16) float sc[4];       // sp+144 / sp+192
    alignas(16) float twist[4];    // sp+160
    auto hamilton = [](vec4f vf11, vec4f vf12) {
        vec4f vf13 = vmul(vf11, vf12);
        vf13.x = vaddbc_y(vf13, vf13).x;
        vf13.x = vaddbc_z(vf13, vf13).x;
        vf13.w = vsubbc_x(vf13, vf13).w;
        const vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
        const vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
        const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
        vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
        return vadd_xyz(vf13, vf16);
    };
    // 4000ee98 / 4000efb8: GetLimitationQuaternion inlined, the clamped branch.
    auto clampToMax = [&](float* dst, const float* src) {
        const float half = iosGetACosfExact(src[3]);
        const float full = ps2_fadd(half, half);
        const bool clamp = (full < 0.0f) ? (maxAngle < -full) : (maxAngle < full);
        if (!clamp)
            return false;
        iosGetSinCosf(sc, (full < 0.0f) ? ps2_fmul(-maxAngle, 0.5f) : ps2_fmul(maxAngle, 0.5f));
        store(dst, normalize3(load(src)));
        store(dst, vmulbc_xyz_x(load(dst), qmtc2(sc[1])));
        dst[3] = sc[0];
        return true;
    };

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(q), vf14, vf15, vf16);
    const vec4f vf8 = load(axis);
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    store(rotAxis, vmaddbc_w(acc, VF00, vf8));
    iosGetArbitraryUpVectorElement(up, axis);
    GetDifferencialQuaternionWithNoRegularize(diff, rotAxis, axis, up);  // 0x4000ee8c

    if (!clampToMax(out, diff))
        std::memcpy(out, diff, 16);

    const vec4f conj = vmulbc_xyz_x(load(diff), vsubbc_w(VF00, VF00));  // vsubbc.x.w: x = -1
    store(twist, hamilton(conj, load(q)));
    clampToMax(twist, twist);
    store(out, hamilton(load(out), load(twist)));
}

// Exact port of GetMirrorQuaternion (PREVIEW KERNEL 0x4000FBC0)
// UPGRADED: mods -- GetMirrorQuaternion is hookable
inline void GetMirrorQuaternion(float* out, const float* q, int32_t plane) {
    AOM_MOD_HOOK(GetMirrorQuaternion, out, q, plane);
    out[0] = q[0];
    out[1] = q[1];
    out[2] = q[2];
    out[3] = q[3];  // lq/sq, in the delay slot
    switch (plane) {
    case 0:
        out[0] = -out[0];
        break;  // 4000fbe8
    case 1:
        out[1] = -out[1];
        break;  // 4000fbf8
    case 2:
        out[2] = -out[2];
        break;  // 4000fc08
    case 3:
        out[0] = -out[0];
        out[2] = -out[2];
        break;  // 4000fc38 (table[3])
    case 4:
        out[0] = -out[0];
        out[1] = -out[1];
        break;  // 4000fc18 (table[4])
    case 5:
        out[1] = -out[1];
        out[2] = -out[2];
        break;  // 4000fc58
    default:
        out[0] = -out[0];
        out[1] = -out[1];
        out[2] = -out[2];
        break;  // 4000fc78, = [6]
    }
}

// Exact port of GetQuaternionAxisRotInfo (PREVIEW KERNEL 0x40010CA8)
// UPGRADED: mods -- GetQuaternionAxisRotInfo is hookable
inline float GetQuaternionAxisRotInfo(float* axis, const float* q) {
    AOM_MOD_HOOK(GetQuaternionAxisRotInfo, axis, q);
    const float lenSq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
    if (lenSq == 0.0f) {
        axis[0] = ::ZUnitVector[0];
        axis[1] = ::ZUnitVector[1];
        axis[2] = ::ZUnitVector[2];
        axis[3] = ::ZUnitVector[3];
        return 0.0f;
    }
    const float qw = q[3];
    const float inv = ::vu0::vrsqrt(1.0f, lenSq);  // 40010cfc vrsqrt Q,vf0w,vf7w
    const float nx = q[0] * inv, ny = q[1] * inv, nz = q[2] * inv;
    axis[0] = nx;
    axis[1] = ny;
    axis[2] = nz;
    axis[3] = qw;
    const float a = iosGetACosfExact(qw);
    return a + a;  // 40010d14 add.s f0,f0,f0
}

// Exact port of GetQuaternionByAxisDirZX (RETAIL KERNEL 0x4000FF08)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000DF40 -- the swing is the GetDifferencialQuaternionWithNoRegularize call and the twist angle is negated
// UPGRADED: mods -- GetQuaternionByAxisDirZX is hookable
inline void GetQuaternionByAxisDirZX(float* q, const float* zDir, const float* xDir) {
    AOM_MOD_HOOK(GetQuaternionByAxisDirZX, q, zDir, xDir);
    using namespace ::vu0;
    GetDifferencialQuaternionWithNoRegularize(q, zDir, ::ZUnitVector, ::XUnitVector);

    // ---- P5-P7: the conjugate's rows (row3 = vf0) times xDir; v.z := 0; normalise ----
    vec4f r0, r1, r2;
    quat_matrix_rows(vmulbc_xyz_x(load(q), vsubbc_w(VF00, VF00)), r0, r1, r2);  // vsubbc.x.w: -1
    alignas(16) float v[4];                                                     // sp+64
    store(v, mat4_mul_vec4(r0, r1, r2, VF00, load(xDir)));
    v[2] = 0.0f;  // sw zero,72(sp)
    store(v, normalize3(load(v)));

    // ---- P8: twist about ZUnitVector by the negated fixed-point atan2 angle (sll/subu/sra) ----
    const float ang = iosGetATan2fExact(v[1], v[0]);
    const int32_t ticks = ps2_cvt_w_s(ps2_div(ps2_fmul(ang, 32768.0f), 0x1.921fb4p+1f));
    const int16_t bang = static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(ticks) << 16)) >> 16);
    alignas(16) float tw[4];
    SetQuaternionByAxisRotateVWithNoRegularize(tw, bang, ::ZUnitVector);

    // ---- P9: out = twist (x) swing, the VU0 Hamilton block ----
    store(q, quat_mul(load(tw), load(q)));
}

// Exact port of GetQuaternionByAxisDirZY (RETAIL KERNEL 0x4000FB70)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000DC80 -- the swing is the GetDifferencialQuaternionWithNoRegularize call
// UPGRADED: mods -- GetQuaternionByAxisDirZY is hookable
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir) {
    AOM_MOD_HOOK(GetQuaternionByAxisDirZY, q, zDir, yDir);
    using namespace ::vu0;
    GetDifferencialQuaternionWithNoRegularize(q, zDir, ::ZUnitVector, ::YUnitVector);

    // ---- P5-P7: the conjugate's rows (row3 = vf0) times yDir; v.z := 0; normalise ----
    vec4f r0, r1, r2;
    quat_matrix_rows(vmulbc_xyz_x(load(q), vsubbc_w(VF00, VF00)), r0, r1, r2);  // vsubbc.x.w: -1
    alignas(16) float v[4];                                                     // sp+64
    store(v, mat4_mul_vec4(r0, r1, r2, VF00, load(yDir)));
    v[2] = 0.0f;  // sw zero,72(sp)
    store(v, normalize3(load(v)));

    // ---- P8: twist about ZUnitVector by the fixed-point atan2 angle (sll/sra, no negation) ----
    const float ang = iosGetATan2fExact(v[0], v[1]);
    const int16_t bang = static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(ang, 32768.0f), 0x1.921fb4p+1f)));
    alignas(16) float tw[4];
    SetQuaternionByAxisRotateVWithNoRegularize(tw, bang, ::ZUnitVector);

    // ---- P9: out = twist (x) swing, the VU0 Hamilton block ----
    store(q, quat_mul(load(tw), load(q)));
}

// Exact port of GetQuaternionByAxisDirZYExact (RETAIL KERNEL 0x4000FD18):
// UPGRADED: mods -- GetQuaternionByAxisDirZYExact is hookable
inline void GetQuaternionByAxisDirZYExact(float* q, const float* zDir, const float* yDir) {
    AOM_MOD_HOOK(GetQuaternionByAxisDirZYExact, q, zDir, yDir);
    const float* const zAxisArr = ::ZUnitVector;
    const float* const yAxisArr = ::YUnitVector;

    // ---- P1: swing ----                                              [0x4000fd40]
    GetDifferencialQuaternionWithNoRegularize(q, zDir, zAxisArr, yAxisArr);

    // ---- P2: normalize the swing, all four lanes ----                 [0x4000fd48-fd68]
    {
        const float a = q[0], b = q[1], c = q[2], d = q[3];
        const float rq = vu0::vrsqrt(1.0f, a * a + b * b + c * c + d * d);
        q[0] = a * rq;
        q[1] = b * rq;
        q[2] = c * rq;
        q[3] = d * rq;
    }

    // ---- P3: conjugate (dest .xyz -- w NOT negated) ----              [0x4000fd70-fd7c]
    const float cx = -q[0], cy = -q[1], cz = -q[2], cw = q[3];

    // ---- P4: quat->matrix on the conjugate, TRANSPOSED row layout ---- [0x4000fd80-fdf4]
    const float xx = cx * cx, yy = cy * cy, zz = cz * cz;
    const float xy = cx * cy, xz = cx * cz, yz = cy * cz;
    const float wx = cw * cx, wy = cw * cy, wz = cw * cz;
    const float r0[3] = {1.0f - 2.0f * (yy + zz), 2.0f * (xy - wz), 2.0f * (xz + wy)};
    const float r1[3] = {2.0f * (xy + wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz - wx)};
    const float r2[3] = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (xx + yy)};

    // ---- P5: v = sum(yDir[i] * row_i); v.z := 0; normalize ----       [0x4000fdf8-fe48]
    float vx = r0[0] * yDir[0] + r1[0] * yDir[1] + r2[0] * yDir[2];
    float vy = r0[1] * yDir[0] + r1[1] * yDir[1] + r2[1] * yDir[2];
    const float nq = vu0::vrsqrt(1.0f, vx * vx + vy * vy);  // v.z zeroed @0x4000fe24
    vx *= nq;
    vy *= nq;

    // ---- P6/P7: float-radian twist about +Z, no fixed-point step ---- [0x4000fe4c-fe94]
    const float ang = iosGetATan2fExact(vx, vy);  // 0x40011cc0 (f12=v.x, f13=v.y)
    float sc[4];
    iosGetSinCosf(sc, ang * 0.5f);  // 0x40011618 -> { cos, sin, 0, 0 }
    const float tw[4] = {zAxisArr[0] * sc[1], zAxisArr[1] * sc[1], zAxisArr[2] * sc[1], sc[0]};

    // ---- P8: out = twist (x) swing (cross = v_twist x v_swing) ----   [0x4000fe98-fec8]
    const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
    q[0] = sw * tw[0] + tw[3] * sx + (tw[1] * sz - tw[2] * sy);
    q[1] = sw * tw[1] + tw[3] * sy + (tw[2] * sx - tw[0] * sz);
    q[2] = sw * tw[2] + tw[3] * sz + (tw[0] * sy - tw[1] * sx);
    q[3] = sw * tw[3] - (sx * tw[0] + sy * tw[1] + sz * tw[2]);

    // ---- P9: reload and normalize all four lanes ----                 [0x4000fecc-feec]
    const float n0 = q[0], n1 = q[1], n2 = q[2], n3 = q[3];
    const float rn = vu0::vrsqrt(1.0f, n0 * n0 + n1 * n1 + n2 * n2 + n3 * n3);
    q[0] = n0 * rn;
    q[1] = n1 * rn;
    q[2] = n2 * rn;
    q[3] = n3 * rn;
}

// Exact port of GetQuaternionByDegEulerYXZ (PREVIEW KERNEL 0x40010A98)
// UPGRADED: mods -- GetQuaternionByDegEulerYXZ is hookable
inline void GetQuaternionByDegEulerYXZ(float* q, float xDeg, float yDeg, float zDeg) {
    AOM_MOD_HOOK(GetQuaternionByDegEulerYXZ, q, xDeg, yDeg, zDeg);
    const float* const yAxis = ::YUnitVector;
    const float* const xAxis = ::XUnitVector;
    const float* const zAxis = ::ZUnitVector;
    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;  // 0x40010AC0 sqc2 vf0,0(s0)
    bool touched = false;

    auto rung = [&](float deg, const float* axis) {
        const int32_t raw = static_cast<int32_t>((deg * 32768.0f) / 180.0f);        // cvt.w.s
        const int16_t ang = static_cast<int16_t>(0u - static_cast<uint32_t>(raw));  // subu + sra
        float rot[4];
        SetQuaternionByAxisRotateVWithNoRegularize(rot, ang, axis);  // jal 0x4000F9D8
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    };
    if (yDeg != 0.0f)
        rung(yDeg, yAxis);  // 0x40010AD0
    if (xDeg != 0.0f)
        rung(xDeg, xAxis);  // 0x40010B4C
    if (zDeg != 0.0f)
        rung(zDeg, zAxis);  // 0x40010BD4

    if (touched) {  // 0x40010C68..0x40010C84
        const float n0 = q[0], n1 = q[1], n2 = q[2], n3 = q[3];
        const float rn = vu0::vrsqrt(1.0f, n0 * n0 + n1 * n1 + n2 * n2 + n3 * n3);
        q[0] = n0 * rn;
        q[1] = n1 * rn;
        q[2] = n2 * rn;
        q[3] = n3 * rn;
    }
}

// Exact port of GetQuaternionByEulerXYZ (PREVIEW KERNEL 0x400106D8)
// UPGRADED: mods -- GetQuaternionByEulerXYZ is hookable
inline void GetQuaternionByEulerXYZ(float* q, float rx, float ry, float rz) {
    AOM_MOD_HOOK(GetQuaternionByEulerXYZ, q, rx, ry, rz);
    // @0x40010700: sqc2 vf0,0(s0) -- vf0 is (0,0,0,1), so the accumulator starts at identity.
    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;
    // @0x400106dc: daddu v0,zero,zero -- the "any axis applied" flag the tail tests.
    bool applied = false;

    auto applyAxis = [&](float angle, float ax, float ay, float az) {
        // @0x40010710 / 0x40010790 / 0x4001081c: c.eq.s angle,0.0 ; bc1t past this rung.
        if (angle == 0.0f)
            return;

        // @0x4001071c-0x4001073c: f0 = angle * 32768.0f, then f0 = f0 / 3.1415925f.  Two
        // separate operations, not one folded reciprocal.
        int32_t fixed = static_cast<int32_t>((angle * 32768.0f) / 3.1415925f);
        // @0x40010748-0x40010754: sll a1,a1,16 ; subu a1,zero,a1 ; sra a1,a1,16.
        uint32_t t = static_cast<uint32_t>(fixed) << 16;
        t = 0u - t;
        const int16_t fixedAngle = static_cast<int16_t>(static_cast<int32_t>(t) >> 16);

        const int16_t half = static_cast<int16_t>(static_cast<int32_t>(fixedAngle) >> 1);
        const float sinH = iosGetTableSin(half);
        const float cosH = iosGetTableCos(half);
        const float px = ax * sinH, py = ay * sinH, pz = az * sinH, pw = cosH;

        const float bx = q[0], by = q[1], bz = q[2], bw = q[3];
        q[0] = pw * bx + px * bw + py * bz - pz * by;
        q[1] = pw * by - px * bz + py * bw + pz * bx;
        q[2] = pw * bz + px * by - py * bx + pz * bw;
        q[3] = pw * bw - px * bx - py * by - pz * bz;

        // @0x4001078c / 0x40010818 / 0x400108a4: addiu v0,zero,1
        applied = true;
    };

    // @0x40010708/0c: a2 = 0x40033040 XUnitVector, angle f12 = the FIRST float.
    applyAxis(rx, 1.0f, 0.0f, 0.0f);
    // @0x40010798/b8: a2 = 0x40033050 YUnitVector, angle f21 = f13 = the SECOND float.
    applyAxis(ry, 0.0f, 1.0f, 0.0f);
    // @0x40010824/44: a2 = 0x40033060 ZUnitVector, angle f22 = f14 = the THIRD float.
    applyAxis(rz, 0.0f, 0.0f, 1.0f);

    // @0x400108a8: beql v0,zero,0x400108D8 -- with no axis applied the identity is returned
    // unnormalized.  Otherwise @0x400108b0-0x400108d0, a FOUR-component normalize.
    if (applied) {
        const float lenSq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
        const float invLen = ::vu0::vrsqrt(1.0f, lenSq);
        q[0] *= invLen;
        q[1] *= invLen;
        q[2] *= invLen;
        q[3] *= invLen;
    }
}

// Exact port of GetQuaternionByEulerXYZExact (RETAIL KERNEL 0x40010F18):
// UPGRADED: mods -- GetQuaternionByEulerXYZExact is hookable
inline void GetQuaternionByEulerXYZExact(float* q, float rx, float ry, float rz) {
    AOM_MOD_HOOK(GetQuaternionByEulerXYZExact, q, rx, ry, rz);
    const float* const xAxis = ::XUnitVector;
    const float* const yAxis = ::YUnitVector;
    const float* const zAxis = ::ZUnitVector;

    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;           // sqc2 vf0,0(s2)  [0x40010f48]
    bool touched = false;  // v1             [0x40010f1c]

    // ---- block 1: X axis, angle f12 ----                                 [0x40010f5c-efd0]
    if (rx != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-rx) * 0.5f);  // jal 0x40011618
        const float rot[4] = {xAxis[0] * sc[1], xAxis[1] * sc[1], xAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- block 2: Y axis, angle f13 ----                                 [0x40010fd4-f054]
    if (ry != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-ry) * 0.5f);
        const float rot[4] = {yAxis[0] * sc[1], yAxis[1] * sc[1], yAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- block 3: Z axis, angle f14 ----                                 [0x40011058-f0d8]
    if (rz != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-rz) * 0.5f);
        const float rot[4] = {zAxis[0] * sc[1], zAxis[1] * sc[1], zAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- normalize all four lanes, ONLY if a block ran ----              [0x400110dc-f104]
    if (touched) {
        const float n0 = q[0], n1 = q[1], n2 = q[2], n3 = q[3];
        const float rn = vu0::vrsqrt(1.0f, n0 * n0 + n1 * n1 + n2 * n2 + n3 * n3);
        q[0] = n0 * rn;
        q[1] = n1 * rn;
        q[2] = n2 * rn;
        q[3] = n3 * rn;
    }
}

// Exact port of GetQuaternionByEulerYXZExact (RETAIL KERNEL 0x40010590):
// UPGRADED: mods -- GetQuaternionByEulerYXZExact is hookable
inline void GetQuaternionByEulerYXZExact(float* q, float pitchX, float yawY, float rollZ) {
    AOM_MOD_HOOK(GetQuaternionByEulerYXZExact, q, pitchX, yawY, rollZ);
    const float* const yAxis = ::YUnitVector;
    const float* const xAxis = ::XUnitVector;
    const float* const zAxis = ::ZUnitVector;

    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;           // sqc2 vf0,0(s2)  [0x400105c0]
    bool touched = false;  // v1             [0x40010594]

    // ---- block 1: Y axis, angle f13 ----                                 [0x400105d4-e648]
    if (yawY != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-yawY) * 0.5f);  // jal 0x40011618
        const float rot[4] = {yAxis[0] * sc[1], yAxis[1] * sc[1], yAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];  // vf11
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;  // [0x40010648]
    }

    // ---- block 2: X axis, angle f12 ----                                 [0x4001064c-e6cc]
    if (pitchX != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-pitchX) * 0.5f);
        const float rot[4] = {xAxis[0] * sc[1], xAxis[1] * sc[1], xAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;  // [0x400106cc]
    }

    // ---- block 3: Z axis, angle f14 ----                                 [0x400106d0-e750]
    if (rollZ != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-rollZ) * 0.5f);
        const float rot[4] = {zAxis[0] * sc[1], zAxis[1] * sc[1], zAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;  // [0x40010750]
    }

    // ---- normalize all four lanes, ONLY if a block ran ----              [0x40010754-e77c]
    if (touched) {
        const float n0 = q[0], n1 = q[1], n2 = q[2], n3 = q[3];
        const float rn = vu0::vrsqrt(1.0f, n0 * n0 + n1 * n1 + n2 * n2 + n3 * n3);
        q[0] = n0 * rn;
        q[1] = n1 * rn;
        q[2] = n2 * rn;
        q[3] = n3 * rn;
    }
}

// Exact port of GetQuaternionByEulerZXY (PREVIEW KERNEL 0x400104C0)
// UPGRADED: mods -- GetQuaternionByEulerZXY is hookable
inline void GetQuaternionByEulerZXY(float* q, float rx, float ry, float rz) {
    AOM_MOD_HOOK(GetQuaternionByEulerZXY, q, rx, ry, rz);
    // @0x400104e8: sqc2 vf0,0(s0) -- vf0 is (0,0,0,1), so the accumulator starts at identity.
    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;
    // @0x400104c4: daddu v0,zero,zero -- the "any axis applied" flag the tail tests.
    bool applied = false;

    auto applyAxis = [&](float angle, float ax, float ay, float az) {
        // @0x400104f8 / 0x40010578 / 0x40010604: c.eq.s angle,0.0 ; bc1t past this rung.
        if (angle == 0.0f)
            return;

        // @0x40010504-0x40010524: f0 = angle * 32768.0f, then f0 = f0 / 3.1415925f.  Two
        // separate operations, not one folded reciprocal.
        int32_t fixed = static_cast<int32_t>((angle * 32768.0f) / 3.1415925f);
        // @0x40010530-0x4001053c: sll a1,a1,16 ; subu a1,zero,a1 ; sra a1,a1,16.
        uint32_t t = static_cast<uint32_t>(fixed) << 16;
        t = 0u - t;
        const int16_t fixedAngle = static_cast<int16_t>(static_cast<int32_t>(t) >> 16);

        const int16_t half = static_cast<int16_t>(static_cast<int32_t>(fixedAngle) >> 1);
        const float sinH = iosGetTableSin(half);
        const float cosH = iosGetTableCos(half);
        const float px = ax * sinH, py = ay * sinH, pz = az * sinH, pw = cosH;

        const float bx = q[0], by = q[1], bz = q[2], bw = q[3];
        q[0] = pw * bx + px * bw + py * bz - pz * by;
        q[1] = pw * by - px * bz + py * bw + pz * bx;
        q[2] = pw * bz + px * by - py * bx + pz * bw;
        q[3] = pw * bw - px * bx - py * by - pz * bz;

        // @0x40010574 / 0x40010600 / 0x4001068c: addiu v0,zero,1
        applied = true;
    };

    // @0x400104f4: a2 = 0x40033060 ZUnitVector, angle f14 = the THIRD float.
    applyAxis(rz, 0.0f, 0.0f, 1.0f);
    // @0x400105a0: a2 = 0x40033040 XUnitVector, angle f21 = f12 = the FIRST float.
    applyAxis(rx, 1.0f, 0.0f, 0.0f);
    // @0x4001062c: a2 = 0x40033050 YUnitVector, angle f22 = f13 = the SECOND float.
    applyAxis(ry, 0.0f, 1.0f, 0.0f);

    // @0x40010690: beql v0,zero,0x400106c0 -- with no axis applied the identity is returned
    // unnormalized.  Otherwise @0x40010698-0x400106b8: vmul.xyzw vf15,vf14,vf14; three
    // vaddbc.x.{y,z,w} fold the sum into .x; vrsqrt Q,vf0w,vf15x; vmulq.xyzw vf15,vf14,Q.
    if (applied) {
        const float lenSq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
        const float invLen = ::vu0::vrsqrt(1.0f, lenSq);
        q[0] *= invLen;
        q[1] *= invLen;
        q[2] *= invLen;
        q[3] *= invLen;
    }
}

// Exact port of GetQuaternionByEulerZXYExact (RETAIL KERNEL 0x40010AE8):
// UPGRADED: mods -- GetQuaternionByEulerZXYExact is hookable
inline void GetQuaternionByEulerZXYExact(float* q, float rx, float ry, float rz) {
    AOM_MOD_HOOK(GetQuaternionByEulerZXYExact, q, rx, ry, rz);
    const float* const xAxis = ::XUnitVector;
    const float* const yAxis = ::YUnitVector;
    const float* const zAxis = ::ZUnitVector;

    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;           // sqc2 vf0,0(s2)  [0x40010b18]
    bool touched = false;  // v1

    // ---- block 1: Z axis, angle f14 ----                                 [0x40010b2c-eba0]
    if (rz != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-rz) * 0.5f);  // jal 0x40011618
        const float rot[4] = {zAxis[0] * sc[1], zAxis[1] * sc[1], zAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- block 2: X axis, angle f12 ----                                 [0x40010ba4-ec24]
    if (rx != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-rx) * 0.5f);
        const float rot[4] = {xAxis[0] * sc[1], xAxis[1] * sc[1], xAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- block 3: Y axis, angle f13 ----                                 [0x40010c28-eca8]
    if (ry != 0.0f) {
        float sc[4];
        iosGetSinCosf(sc, (-ry) * 0.5f);
        const float rot[4] = {yAxis[0] * sc[1], yAxis[1] * sc[1], yAxis[2] * sc[1], sc[0]};
        const float sx = q[0], sy = q[1], sz = q[2], sw = q[3];
        q[0] = sw * rot[0] + rot[3] * sx + (rot[1] * sz - rot[2] * sy);
        q[1] = sw * rot[1] + rot[3] * sy + (rot[2] * sx - rot[0] * sz);
        q[2] = sw * rot[2] + rot[3] * sz + (rot[0] * sy - rot[1] * sx);
        q[3] = sw * rot[3] - (sx * rot[0] + sy * rot[1] + sz * rot[2]);
        touched = true;
    }

    // ---- normalize all four lanes, ONLY if a block ran ----              [0x40010cac-ecd4]
    if (touched) {
        const float n0 = q[0], n1 = q[1], n2 = q[2], n3 = q[3];
        const float rn = vu0::vrsqrt(1.0f, n0 * n0 + n1 * n1 + n2 * n2 + n3 * n3);
        q[0] = n0 * rn;
        q[1] = n1 * rn;
        q[2] = n2 * rn;
        q[3] = n3 * rn;
    }
}

// Exact port of GetQuaternionFromMatrix (PREVIEW KERNEL 0x4000FFE0)
// UPGRADED: mods -- GetQuaternionFromMatrix is hookable
//   The Shoemake step (matrixToQuaternionShoemake) runs on the TRANSPOSE of m, so the result inverts the
//   game's own quat->matrix block (row0 = (1-2(yy+zz), 2(xy-zw), 2(xz+yw))).
inline void GetQuaternionFromMatrix(float* q, const float* m) {
    AOM_MOD_HOOK(GetQuaternionFromMatrix, q, m);
    Mat4 t;
    iosTransposeMatrix(t, *reinterpret_cast<const Mat4*>(m));  // 0x4000FFF0 jal 0x4000C9C0 (a0 = sp)
    matrixToQuaternionShoemake(q, &t.m[0][0]);                 // 0x4000FFFC jal 0x4000DA90 (a1 = sp)
}

// Exact port of GetRotLimitationQuaternion (PREVIEW KERNEL 0x4000ED20):
// UPGRADED: mods -- GetRotLimitationQuaternion is hookable
inline int32_t GetRotLimitationQuaternion(float* out, const float* q, const float* limits) {
    AOM_MOD_HOOK(GetRotLimitationQuaternion, out, q, limits);
    alignas(16) float euler[4];  // sp+0
    GetEulerYXZFromQuaternion(euler, q);
    bool limited = false;  // s2
    // 0x4000ed54..0x4000ee8c: each angle whose magnitude is strictly above its limit becomes +/-limit.
    for (int i = 0; i < 3; ++i) {
        const float e = euler[i];
        const float lim = limits[i];
        if ((e < 0.0f) ? (lim < -e) : (lim < e)) {
            euler[i] = (0.0f < e) ? lim : -lim;
            limited = true;
        }
    }

    ::vu0::store(out, ::vu0::VF00);  // 0x4000ee94 sqc2 vf0
    bool touched = false;            // v0
    // 0x4000ee9c..0x4000f038: Y (euler[1]), X (euler[0]), Z (euler[2]); the axes by reloc name.
    const float* const axes[3] = {::YUnitVector, ::XUnitVector, ::ZUnitVector};
    const int lanes[3] = {1, 0, 2};
    for (int k = 0; k < 3; ++k) {
        const float e = euler[lanes[k]];
        if (e == 0.0f)
            continue;
        const int32_t raw = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(e, 32768.0f), 0x1.921fb4p+1f));
        const int16_t ang = static_cast<int16_t>(0u - static_cast<uint32_t>(raw));  // sll/subu/sra
        alignas(16) float rot[4];                                                   // sp+16 / sp+32 / sp+48
        SetQuaternionByAxisRotateVWithNoRegularize(rot, ang, axes[k]);
        ::vu0::store(out, ::vu0::quat_mul(::vu0::load(rot), ::vu0::load(out)));
        touched = true;
    }
    if (touched) {  // 0x4000f044: 4-lane vaddbc sum, vrsqrt, vmulq.xyzw
        const ::vu0::vec4f v = ::vu0::load(out);
        ::vu0::store(out, ::vu0::vmulq(v, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot4(v, v))));
    }
    return limited;
}

// Exact port of GetStabYRotQuaternion (RETAIL KERNEL 0x400101D0)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000E200 -- the shortest arc is a GetDifferencialQuaternionWithNoRegularize call
// UPGRADED: mods -- GetStabYRotQuaternion is hookable
inline void GetStabYRotQuaternion(float* out, const float* q) {
    AOM_MOD_HOOK(GetStabYRotQuaternion, out, q);
    using namespace ::vu0;
    const vec4f vq = load(q);
    vec4f sq = vmul(vq, vq);             // vf5
    vec4f dir = vmr32(vq);               // vf6: every lane is rewritten below
    const vec4f p7 = vmul(dir, vq);      // vf7
    dir.z = vaddbc_y(VF00, p7).z;        // vaddbc.z.y
    dir.z = vsubbc_w(dir, p7).z;         // vsubbc.z.w
    dir.y = vsubbc_x(VF00, sq).y;        // vsubbc.y.x
    dir.y = vsubbc_z(dir, sq).y;         // vsubbc.y.z
    dir.x = vaddbc_z(p7, p7).x;          // vaddbc.x.z
    dir.w = vsub(VF00, VF00).w;          // vsub.w
    sq = vmove_w(sq, vadd(VF00, VF00));  // vadd.w: 2
    dir = vmulbc_xyz_w(dir, sq);         // vmulbc.xyz.w
    dir.y = vaddbc_w(dir, VF00).y;       // vaddbc.y.w: + 1
    alignas(16) float axisY[4];          // sp+16
    store(axisY, dir);
    alignas(16) float diff[4];                                                             // sp+0
    GetDifferencialQuaternionWithNoRegularize(diff, ::YUnitVector, axisY, ::ZUnitVector);  // 0x40010234
    store(out, quat_mul(load(q), load(diff)));  // q reloaded after the call (0x40010240)
    const vec4f v = load(out);
    store(out, vmulq(v, vrsqrt(VF00.w, dot4(v, v))));
}

// Exact port of GetYRotQuaternionFromDir (PREVIEW KERNEL 0x400100F8):
// UPGRADED: mods -- GetYRotQuaternionFromDir is hookable
inline void GetYRotQuaternionFromDir(float* q, const float* dir) {
    AOM_MOD_HOOK(GetYRotQuaternionFromDir, q, dir);
    const float axisY = (dir[0] < 0.0f) ? 1.0f : -1.0f;
    const float cosHalf = ::vu0::ps2_sqrt((dir[2] + 1.0f) * 0.5f);
    const float sinHalf = ::vu0::ps2_sqrt((1.0f - dir[2]) * 0.5f);
    q[0] = 0.0f;
    q[1] = axisY * sinHalf;
    q[2] = 0.0f;
    q[3] = cosHalf;  // 0x40010160 swc1 f1,12(a0)
}

// Exact port of GetZDirFromQuaternion (PREVIEW KERNEL 0x400109F8)
// UPGRADED: mods -- GetZDirFromQuaternion is hookable
inline void GetZDirFromQuaternion(float* dir, const float* q) {
    AOM_MOD_HOOK(GetZDirFromQuaternion, dir, q);
    float i = q[0], j = q[1], k = q[2], s = q[3];
    dir[0] = 2 * (i * k - s * j);      // 40010a80  row 2 of the rotation matrix, NOT column 2
    dir[1] = 2 * (j * k + s * i);      // 40010a84
    dir[2] = 1 - 2 * (i * i + j * j);  // 40010a88
    dir[3] = 0.0f;                     // 40010a8c  sw zero,12(a0)
}

// Exact port of InitQuaternionDrive (PREVIEW KERNEL 0x4000F898):
// UPGRADED: mods -- InitQuaternionDrive is hookable
inline void InitQuaternionDrive() {
    AOM_MOD_HOOK(InitQuaternionDrive);
    auto& s = getQuatState();
    s.stackPtr = 0;
    s.stack[0][0] = 0;  // sqc2 vf0: (0, 0, 0, 1)
    s.stack[0][1] = 0;
    s.stack[0][2] = 0;
    s.stack[0][3] = 1;
}

// Exact port of InvertCurrentQuaternion (PREVIEW KERNEL 0x4000F5C8):
// UPGRADED: mods -- InvertCurrentQuaternion is hookable
inline void InvertCurrentQuaternion() {
    AOM_MOD_HOOK(InvertCurrentQuaternion);
    float* const cur = getQuatState().stack[getQuatState().stackPtr];
    cur[0] = -cur[0];
    cur[1] = -cur[1];
    cur[2] = -cur[2];
}

// Exact port of MultiCurrentQuaternion (PREVIEW KERNEL 0x4000F518)
// UPGRADED: mods -- MultiCurrentQuaternion is hookable
//   current = input (x) current: vf11 = current, vf12 = input, cross term vopmula ACC,vf12,vf11.
inline void MultiCurrentQuaternion(const float* q) {
    AOM_MOD_HOOK(MultiCurrentQuaternion, q);
    namespace lane = ::vu0::detail_vu0;
    float* const cur = getQuatState().stack[getQuatState().stackPtr];
    const ::vu0::vec4f vf11 = ::vu0::load(cur);
    const ::vu0::vec4f vf12 = ::vu0::load(q);
    ::vu0::vec4f vf13 = ::vu0::vmul(vf11, vf12);
    vf13.x = lane::vuAdd(vf13.x, vf13.y);
    vf13.x = lane::vuAdd(vf13.x, vf13.z);
    vf13.w = lane::vuSub(vf13.w, vf13.x);
    const ::vu0::vec4f vf14 = ::vu0::vmulbc_xyz_w(vf12, vf11);
    const ::vu0::vec4f vf15 = ::vu0::vmulbc_xyz_w(vf11, vf12);
    const ::vu0::vec4f vf16 = ::vu0::vopmsub(::vu0::vopmula(vf12, vf11), vf11, vf12);
    vf13 = ::vu0::vmove_xyz(vf13, ::vu0::vadd_xyz(vf14, vf15));
    vf13 = ::vu0::vadd_xyz(vf13, vf16);
    ::vu0::store(cur, vf13);
}

// Exact port of MultiCurrentQuaternionL (PREVIEW KERNEL 0x4000F570):
// UPGRADED: mods -- MultiCurrentQuaternionL is hookable
inline void MultiCurrentQuaternionL(const float* q) {
    AOM_MOD_HOOK(MultiCurrentQuaternionL, q);
    float* const cur = getQuatState().stack[getQuatState().stackPtr];
    float tmp[4];
    quatMul(tmp, cur, q);
    std::memcpy(cur, tmp, 16);
}

// Exact port of MultiMatrixByQuaternion (PREVIEW KERNEL 0x4000FB28):
// UPGRADED: mods -- MultiMatrixByQuaternion is hookable
inline void MultiMatrixByQuaternion(const float* q) {
    AOM_MOD_HOOK(MultiMatrixByQuaternion, q);
    float i = q[0], j = q[1], k = q[2], s = q[3];
    float ii = i * i, jj = j * j, kk = k * k;
    float ij = i * j, ik = i * k, jk = j * k, si = s * i, sj = s * j, sk = s * k;
    Mat4 rot;
    std::memset(&rot, 0, sizeof(Mat4));
    rot.m[0][0] = 1 - 2 * (jj + kk);
    rot.m[0][1] = 2 * (ij - sk);
    rot.m[0][2] = 2 * (ik + sj);
    rot.m[1][0] = 2 * (ij + sk);
    rot.m[1][1] = 1 - 2 * (ii + kk);
    rot.m[1][2] = 2 * (jk - si);
    rot.m[2][0] = 2 * (ik - sj);
    rot.m[2][1] = 2 * (jk + si);
    rot.m[2][2] = 1 - 2 * (ii + jj);
    rot.m[3][3] = 1.0f;
    iosMulCurrentMatrixR(rot);
}

// Exact port of PopQuaternion (PREVIEW KERNEL 0x4000F878)
// UPGRADED: mods -- PopQuaternion is hookable
inline void PopQuaternion() {
    AOM_MOD_HOOK(PopQuaternion);
    auto& s = getQuatState();
    const int sp = s.stackPtr - 1;
    s.stackPtr = sp < 0 ? 0 : sp;  // slti / movn
}

// Exact port of PushQuaternion (PREVIEW KERNEL 0x4000F7B8)
// UPGRADED: mods -- PushQuaternion is hookable
inline void PushQuaternion() {
    AOM_MOD_HOOK(PushQuaternion);
    auto& s = getQuatState();
    if (s.stackPtr < 0)
        InitQuaternionDrive();
    s.stackPtr = s.stackPtr + 1;
    if (s.stackPtr >= QUAT_STACK_SIZE)
        s.stackPtr = QUAT_STACK_SIZE - 1;
    std::memcpy(s.stack[s.stackPtr], s.stack[s.stackPtr - 1], 16);
}

// Exact port of PushQuaternionWithNoCopy (PREVIEW KERNEL 0x4000F828)
// UPGRADED: mods -- PushQuaternionWithNoCopy is hookable
inline void PushQuaternionWithNoCopy() {
    AOM_MOD_HOOK(PushQuaternionWithNoCopy);
    auto& s = getQuatState();
    if (s.stackPtr < 0)
        InitQuaternionDrive();
    s.stackPtr = s.stackPtr + 1;
    if (s.stackPtr >= QUAT_STACK_SIZE)
        s.stackPtr = QUAT_STACK_SIZE - 1;
}

// Exact port of RotCurrentQuaternionX (PREVIEW KERNEL 0x4000F620)
// UPGRADED: mods -- RotCurrentQuaternionX is hookable
// Y/Z:
inline void RotCurrentQuaternionX(int16_t angle) {
    AOM_MOD_HOOK(RotCurrentQuaternionX, angle);
    float q[4];
    SetQuaternionByAxisRotateVWithNoRegularize(q, static_cast<int16_t>(-angle), ::XUnitVector);
    MultiCurrentQuaternion(q);
}

// Exact port of RotCurrentQuaternionY (PREVIEW KERNEL 0x4000F6A8).
// UPGRADED: mods -- RotCurrentQuaternionY is hookable
inline void RotCurrentQuaternionY(int16_t angle) {
    AOM_MOD_HOOK(RotCurrentQuaternionY, angle);
    float q[4];  // 0x4000F6E0 jal 0x4000F9D8
    SetQuaternionByAxisRotateVWithNoRegularize(q, static_cast<int16_t>(-angle), ::YUnitVector);
    MultiCurrentQuaternion(q);
}

// Exact port of RotCurrentQuaternionZ (PREVIEW KERNEL 0x4000F730)
// UPGRADED: mods -- RotCurrentQuaternionZ is hookable
inline void RotCurrentQuaternionZ(int16_t angle) {
    AOM_MOD_HOOK(RotCurrentQuaternionZ, angle);
    float q[4];  // 0x4000F768 jal 0x4000F9D8
    SetQuaternionByAxisRotateVWithNoRegularize(q, static_cast<int16_t>(-angle), ::ZUnitVector);
    MultiCurrentQuaternion(q);
}

// Exact port of RotQuaternionXExact (PREVIEW KERNEL 0x4000FCA0):
// UPGRADED: mods -- RotQuaternionXExact is hookable
inline void RotQuaternionXExact(float* out, const float* q, float rad) {
    AOM_MOD_HOOK(RotQuaternionXExact, out, q, rad);
    const float half = -rad * 0.5f;  // 4000fca0 neg.s ; 4000fca4/a8 lui 0x3f00 ; 4000fcc0 mul.s
    float sc[4];
    iosGetSinCosf(sc, half);                          // 4000fcd8 jal 0x40010dd8 -> { cos, sin, 0, 0 }
    const float rot[4] = {sc[1], 0.0f, 0.0f, sc[0]};  // X axis * sin, w = cos
    float res[4];
    quatMul(res, rot, q);  // 4000fd0c..4000fd30: rot is the LEFT operand
    out[0] = res[0];
    out[1] = res[1];
    out[2] = res[2];
    out[3] = res[3];  // sqc2 vf13,0(s3)
}

// Exact port of RotQuaternionYExact (PREVIEW KERNEL 0x4000FD58)
// UPGRADED: mods -- RotQuaternionYExact is hookable
inline void RotQuaternionYExact(float* out, const float* q, float rad) {
    AOM_MOD_HOOK(RotQuaternionYExact, out, q, rad);
    const float half = -rad * 0.5f;  // 4000fd58 neg.s ; 4000fd5c/60 lui 0x3f00 ; 4000fd78 mul.s
    float sc[4];
    iosGetSinCosf(sc, half);                          // 4000fd90 jal 0x40010dd8 -> { cos, sin, 0, 0 }
    const float rot[4] = {0.0f, sc[1], 0.0f, sc[0]};  // Y axis * sin, w = cos
    float res[4];
    quatMul(res, rot, q);  // 4000fdc4..4000fdec: rot is the LEFT operand
    out[0] = res[0];
    out[1] = res[1];
    out[2] = res[2];
    out[3] = res[3];  // sqc2 vf13,0(s3)
}

// Exact port of RotQuaternionZExact (PREVIEW KERNEL 0x4000FE10):
// UPGRADED: mods -- RotQuaternionZExact is hookable
inline void RotQuaternionZExact(float* out, const float* q, float rad) {
    AOM_MOD_HOOK(RotQuaternionZExact, out, q, rad);
    float sc[4];
    iosGetSinCosf(sc, -rad * 0.5f);
    const float r[4] = {0.0f, 0.0f, sc[1], sc[0]};
    float res[4];
    quatMul(res, r, q);  // 0x4000FE94 vopmula ACC,vf12,vf11 (vf12 = rot): rot is the LEFT operand
    out[0] = res[0];
    out[1] = res[1];
    out[2] = res[2];
    out[3] = res[3];
}

// Exact port of SetCurrentQuaternion (PREVIEW KERNEL 0x4000F5F8)
// UPGRADED: mods -- SetCurrentQuaternion is hookable
inline void SetCurrentQuaternion(const float* q) {
    AOM_MOD_HOOK(SetCurrentQuaternion, q);
    std::memcpy(getQuatState().stack[getQuatState().stackPtr], q, 16);
}

// Exact port of SetQuaternionByAxisRotate (PREVIEW KERNEL 0x4000F8B8)
// UPGRADED: mods -- SetQuaternionByAxisRotate is hookable
inline void SetQuaternionByAxisRotate(float* q, float axisX, float axisY, float axisZ, int16_t angle) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotate, q, axisX, axisY, axisZ, angle);
    // sp+0 = (x, y, z, 0); 0x4000f8f0 vrsqrt + vmulq.xyz with no zero test (a zero axis gives 0 * FLT_MAX = 0).
    alignas(16) float n[4];
    ::vu0::store(n, ::vu0::normalize3(::vu0::vec4f{axisX, axisY, axisZ, 0.0f}));
    SetQuaternionByAxisRotateVWithNoRegularize(q, angle, n);
}

// Exact port of SetQuaternionByAxisRotateV (PREVIEW KERNEL 0x4000F990)
// UPGRADED: mods -- SetQuaternionByAxisRotateV is hookable
//   Normalises through vrsqrt (0x4000F9B4) with no zero test, so a zero axis gives
//   (0,0,0,cos(angle/2)), then tail-calls 0x4000F9D8 on the stack copy.
inline void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotateV, q, angle, axis);
    alignas(16) float normAxis[4];
    ::vu0::store(normAxis, ::vu0::normalize3(::vu0::load(axis)));  // vmulq.xyz: w carried
    SetQuaternionByAxisRotateVWithNoRegularize(q, angle, normAxis);
}

// Exact port of SetQuaternionByAxisRotateVExact (RETAIL KERNEL 0x4000F5D0):
// UPGRADED: mods -- SetQuaternionByAxisRotateVExact is hookable
inline void SetQuaternionByAxisRotateVExact(float* q, const float* axis, float rad) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotateVExact, q, axis, rad);
    // 4000f5d8-f5f4: normalize axis.xyz through the VU0 reciprocal square root.
    alignas(16) float n[4];
    ::vu0::store(n, ::vu0::normalize3(::vu0::load(axis)));  // vmulq.xyz keeps axis.w; sqc2 vf5,0(sp)
    SetQuaternionByAxisRotateVWithNoRegularizeRadian(q, n, rad);
}

// Exact port of SetQuaternionByAxisRotateVWithNoRegularize (PREVIEW KERNEL 0x4000F9D8):
// UPGRADED: mods -- SetQuaternionByAxisRotateVWithNoRegularize is hookable
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotateVWithNoRegularize, q, angle, axis);
    const int16_t half = static_cast<int16_t>(static_cast<int32_t>(angle) >> 1);
    const float sinH = iosGetTableSin(half);
    const float cosH = iosGetTableCos(half);
    q[0] = axis[0] * sinH;  // 0x4000FA10 vmulbc.xyzw.x vf5,vf5,vf6 -- all four lanes
    q[1] = axis[1] * sinH;
    q[2] = axis[2] * sinH;
    q[3] = cosH;  // 0x4000FA20 swc1 f0,12(s1) overwrites the w lane
}

// Exact port of SetQuaternionByAxisRotateVWithNoRegularizeRadian (PREVIEW KERNEL 0x40010098):
// UPGRADED: mods -- SetQuaternionByAxisRotateVWithNoRegularizeRadian is hookable
inline void SetQuaternionByAxisRotateVWithNoRegularizeRadian(float* q, const float* axis, float rad) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotateVWithNoRegularizeRadian, q, axis, rad);
    float sc[4];
    iosGetSinCosf(sc, rad * 0.5f);
    q[0] = axis[0] * sc[1];
    q[1] = axis[1] * sc[1];
    q[2] = axis[2] * sc[1];
    q[3] = sc[0];  // 0x400100E4 swc1 f1,12(s0)
}

// Exact port of SetQuaternionByAxisRotateWithNoRegularize (PREVIEW KERNEL 0x4000F918):
// UPGRADED: mods -- SetQuaternionByAxisRotateWithNoRegularize is hookable
inline void SetQuaternionByAxisRotateWithNoRegularize(float* q, float ax, float ay, float az, int16_t angle) {
    AOM_MOD_HOOK(SetQuaternionByAxisRotateWithNoRegularize, q, ax, ay, az, angle);
    const float axis[4] = {ax, ay, az, 0.0f};  // 0x4000F940/44/48 + `sw zero,12(sp)`
    const int16_t half = static_cast<int16_t>(static_cast<int32_t>(angle) >> 1);
    const float sinH = iosGetTableSin(half);  // 0x4000F94C jal 0x40011530
    q[0] = axis[0] * sinH;                    // 0x4000F960 vmulbc.xyzw.x -- all four lanes
    q[1] = axis[1] * sinH;
    q[2] = axis[2] * sinH;
    q[3] = iosGetTableCos(half);  // 0x4000F968 jal 0x40011580 ; 0x4000F970 swc1
}

// Exact port of SetQuaternionByCosineAxisRotateV (PREVIEW KERNEL 0x40010D28):
// UPGRADED: mods -- SetQuaternionByCosineAxisRotateV is hookable
inline void SetQuaternionByCosineAxisRotateV(float* q, const float* axis, float cosAngle) {
    AOM_MOD_HOOK(SetQuaternionByCosineAxisRotateV, q, axis, cosAngle);
    using namespace ::vu0;
    const vec4f vf5 = load(axis);
    vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    alignas(16) float n[4];
    store(n, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // 0x40010d40 vrsqrt / d48 vmulq.xyz
    const float cosHalf = ps2_sqrtf(ps2_fmul(ps2_fadd(cosAngle, 1.0f), 0.5f));
    const float sinHalf = ps2_sqrtf(ps2_fmul(ps2_fsub(1.0f, cosAngle), 0.5f));
    store(q, vmulbc_x(load(n), qmtc2(sinHalf)));  // 0x40010d88 vmulbc.xyzw.x
    q[3] = cosHalf;                               // 0x40010D90 swc1 f1,12(a0)
}

// Exact port of SetQuaternionByCosineAxisRotateVWithNoRegularize (PREVIEW KERNEL 0x40010050):
// UPGRADED: mods -- SetQuaternionByCosineAxisRotateVWithNoRegularize is hookable
inline void SetQuaternionByCosineAxisRotateVWithNoRegularize(float* q, const float* axis, float cosAngle) {
    AOM_MOD_HOOK(SetQuaternionByCosineAxisRotateVWithNoRegularize, q, axis, cosAngle);
    using namespace ::vu0;
    const float cosHalf = ps2_sqrtf(ps2_fmul(ps2_fadd(cosAngle, 1.0f), 0.5f));  // add.s / mul.s / sqrt.s
    const float sinHalf = ps2_sqrtf(ps2_fmul(ps2_fsub(1.0f, cosAngle), 0.5f));
    store(q, vmulbc_x(load(axis), qmtc2(sinHalf)));  // 0x40010084 vmulbc.xyzw.x
    q[3] = cosHalf;                                  // 0x40010090 swc1 f1,12(a0), the jr ra delay slot
}

// Exact port of StabilizeToYRotQuaternion (RETAIL KERNEL 0x400102A8)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40010168 -- no longer a tail call to GetStabYRotQuaternion: the
// quaternion's Y axis is turned back onto YUnitVector, then the result is normalised over xyzw
// UPGRADED: mods -- StabilizeToYRotQuaternion is hookable
inline void StabilizeToYRotQuaternion(float* quat) {
    AOM_MOD_HOOK(StabilizeToYRotQuaternion, quat);
    using namespace ::vu0;
    alignas(16) float diff[4];
    alignas(16) float axisY[4];
    const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
    axisY[0] = ps2_fmul(ps2_fadd(ps2_fmul(y, x), ps2_fmul(w, z)), 2.0f);
    axisY[1] = ps2_fadd(ps2_fmul(ps2_fsub(ps2_fsub(0.0f, ps2_fmul(x, x)), ps2_fmul(z, z)), 2.0f), 1.0f);
    axisY[2] = ps2_fmul(ps2_fsub(ps2_fmul(z, y), ps2_fmul(x, w)), 2.0f);
    axisY[3] = 0.0f;
    GetDifferencialQuaternionWithNoRegularize(diff, ::YUnitVector, axisY, ::ZUnitVector);
    store(quat, quat_mul(load(quat), load(diff)));
    const vec4f q = load(quat);
    const float lenSq =
        ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(q.x, q.x), ps2_fmul(q.y, q.y)), ps2_fmul(q.z, q.z)), ps2_fmul(q.w, q.w));
    store(quat, vmulq(q, vrsqrt(VF00.w, lenSq)));
}

}  // namespace kernel
