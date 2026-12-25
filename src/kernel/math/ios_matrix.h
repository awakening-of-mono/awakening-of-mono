#pragma once
#include "../kernel_decls.h"
#include "ios_math_constants.h"  // ::UnitMatrix

namespace kernel {
// Exact port of iosApplyCurrentMatrix (PREVIEW KERNEL 0x4000C560)
// UPGRADED: mods -- iosApplyCurrentMatrix is hookable
//   out(a0) = v(a1) * current: vf1*v.x + vf2*v.y + vf3*v.z + vf4*v.w, all four lanes.
inline void iosApplyCurrentMatrix(float* out, const float* v) {
    AOM_MOD_HOOK(iosApplyCurrentMatrix, out, v);
    const Mat4& m = getMatrixState().current;
    const float x = v[0], y = v[1], z = v[2], w = v[3];
    float r[4];
    for (int k = 0; k < 4; ++k)
        r[k] = m.m[0][k] * x + m.m[1][k] * y + m.m[2][k] * z + m.m[3][k] * w;
    out[0] = r[0];
    out[1] = r[1];
    out[2] = r[2];
    out[3] = r[3];
}

// Exact port of iosApplyM_Mat (PREVIEW KERNEL 0x4000D4C0):
// UPGRADED: mods -- iosApplyM_Mat is hookable
//   R5900 MMI matrix-vector multiply using parallel integer ops.
//   4-iteration loop: dot product of each matrix row with vector.
//   On PC: standard mat4×vec4.
inline void iosApplyM_Mat(float* out, const float* mat, const float* vec) {
    AOM_MOD_HOOK(iosApplyM_Mat, out, mat, vec);
    for (int i = 0; i < 4; i++) {
        out[i] = mat[i * 4 + 0] * vec[0] + mat[i * 4 + 1] * vec[1] + mat[i * 4 + 2] * vec[2] + mat[i * 4 + 3] * vec[3];
    }
}

// Exact port of iosApplyRotCurrentMatrix (PREVIEW KERNEL 0x4000C580)
// UPGRADED: mods -- iosApplyRotCurrentMatrix is hookable
//   As iosApplyCurrentMatrix, but the last term is vf0*v.w (0x4000C590), so the translation row
//   is not applied and only the w lane gains v.w.
inline void iosApplyRotCurrentMatrix(float* out, const float* v) {
    AOM_MOD_HOOK(iosApplyRotCurrentMatrix, out, v);
    const Mat4& m = getMatrixState().current;
    const float x = v[0], y = v[1], z = v[2], w = v[3];
    float r[4];
    for (int k = 0; k < 4; ++k)
        r[k] = m.m[0][k] * x + m.m[1][k] * y + m.m[2][k] * z + ((k == 3) ? 1.0f : 0.0f) * w;
    out[0] = r[0];
    out[1] = r[1];
    out[2] = r[2];
    out[3] = r[3];
}

// Exact port of iosApplyRotMatrix (PREVIEW KERNEL 0x4000C940):
// UPGRADED: mods -- iosApplyRotMatrix is hookable
inline void iosApplyRotMatrix(Mat4& out, const Mat4& mat, const Mat4& vec) {
    AOM_MOD_HOOK(iosApplyRotMatrix, out, mat, vec);
    const float* m = reinterpret_cast<const float*>(&mat);
    const ::vu0::vec4f vf8 = ::vu0::load(&vec);  // lqc2 vf8,0(a2)
    // vmulabc.x / vmaddabc.y / vmaddabc.z over rows 0-2, then vmaddbc.xyzw.w vf10,vf0,vf8.
    ::vu0::store(&out, ::vu0::mat4_mul_vec4(::vu0::load(m), ::vu0::load(m + 4), ::vu0::load(m + 8), ::vu0::VF00, vf8));
}

// Exact port of iosCopyMatrix (PREVIEW KERNEL 0x4000C918):
// UPGRADED: mods -- iosCopyMatrix is hookable
//   Copies 4 quadwords (64 bytes) from src to dst.
//   Original: lq/sq 4 times (rows 0-3 of 4x4 float matrix).
inline void iosCopyMatrix(Mat4& dst, const Mat4& src) {
    AOM_MOD_HOOK(iosCopyMatrix, dst, src);
    std::memcpy(&dst, &src, sizeof(Mat4));
}

// Exact port of iosDumpFVector (PREVIEW KERNEL 0x400118F0):
// UPGRADED: mods -- iosDumpFVector is hookable
//   Original: jr ra; nop — stripped in preview build. Empty is correct.
inline void iosDumpFVector() {
    AOM_MOD_HOOK(iosDumpFVector);
    /* verified empty at 0x400118F0: jr ra; nop */
}

// Exact port of iosDumpIVector (PREVIEW KERNEL 0x400118F8):
// UPGRADED: mods -- iosDumpIVector is hookable
//   Original: jr ra; nop — stripped in preview build. Empty is correct.
inline void iosDumpIVector() {
    AOM_MOD_HOOK(iosDumpIVector);
    /* verified empty at 0x400118F8: jr ra; nop */
}

// Exact port of iosDumpMatrix (PREVIEW KERNEL 0x4000D0F8):
// UPGRADED: mods -- iosDumpMatrix is hookable
//   Formats label strings, loops 4 rows calling iosDumpFVector for each.
//   Since iosDumpFVector is empty in preview, entire function is a no-op.
//   On PC: use printf for actual debug output.
inline void iosDumpMatrix(const char* label1, const char* label2, const char* format, const float* mat) {
    AOM_MOD_HOOK(iosDumpMatrix, label1, label2, format, mat);
    if (!label1 || !mat)
        return;
    std::printf("[%s%s]\n", label1, label2 ? label2 : "");
    for (int i = 0; i < 4; i++) {
        std::printf("  %10.4f %10.4f %10.4f %10.4f\n", mat[i * 4 + 0], mat[i * 4 + 1], mat[i * 4 + 2], mat[i * 4 + 3]);
    }
}

// Exact port of iosGetCurrentMatrix (PREVIEW KERNEL 0x4000C460):
// UPGRADED: mods -- iosGetCurrentMatrix is hookable
inline void iosGetCurrentMatrix(Mat4& out) {
    AOM_MOD_HOOK(iosGetCurrentMatrix, out);
    out = getMatrixState().current;
}

// Exact port of iosGetCurrentMatrixTrans (PREVIEW KERNEL 0x4000C478)
// UPGRADED: mods -- iosGetCurrentMatrixTrans is hookable
//   `sqc2 vf4,0(a0)`: the translation row lands in the FIRST qword at a0, as iosTransCurrentMatrix
//   (0x4000C048) reads its vector from the first qword.
inline void iosGetCurrentMatrixTrans(Mat4& out) {
    AOM_MOD_HOOK(iosGetCurrentMatrixTrans, out);
    const Mat4& cur = getMatrixState().current;
    out.m[0][0] = cur.m[3][0];
    out.m[0][1] = cur.m[3][1];
    out.m[0][2] = cur.m[3][2];
    out.m[0][3] = cur.m[3][3];
}

// Exact port of iosGetScaleInverseVector (PREVIEW KERNEL 0x40011990)
// UPGRADED: mods -- iosGetScaleInverseVector is hookable
//   Four unconditional FPU `div.s f,1.0,in[i]` (0x400119A4..0x400119E0), lane 3 included.  An
//   R5900 divide by zero gives sign-matched FLT_MAX, which vu0::vdiv models.
inline void iosGetScaleInverseVector(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetScaleInverseVector, out, in);
    out[0] = vu0::vdiv(1.0f, in[0]);
    out[1] = vu0::vdiv(1.0f, in[1]);
    out[2] = vu0::vdiv(1.0f, in[2]);
    out[3] = vu0::vdiv(1.0f, in[3]);
}

// Exact port of iosGetScaleMatrixV (PREVIEW KERNEL 0x4000D248):
// UPGRADED: mods -- iosGetScaleMatrixV is hookable
//   Builds a scale matrix from a scale vector (identity with scale on diagonal).
//   retail-verified: identical logic, constant pool offset 12208→20624
inline void iosGetScaleMatrixV(float* out, const float* scale) {
    AOM_MOD_HOOK(iosGetScaleMatrixV, out, scale);
    // Load identity matrix from constant pool
    out[0] = 1.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 0.0f;
    out[4] = 0.0f;
    out[5] = 1.0f;
    out[6] = 0.0f;
    out[7] = 0.0f;
    out[8] = 0.0f;
    out[9] = 0.0f;
    out[10] = 1.0f;
    out[11] = 0.0f;
    out[12] = 0.0f;
    out[13] = 0.0f;
    out[14] = 0.0f;
    out[15] = 1.0f;
    // Set scale on diagonal
    out[0] = scale[0];   // m[0][0]
    out[5] = scale[1];   // m[1][1]
    out[10] = scale[2];  // m[2][2]
}

// Exact port of iosGetXDirXYZFromMatrix (PREVIEW KERNEL 0x4000D2A8):
// UPGRADED: mods -- iosGetXDirXYZFromMatrix is hookable
inline void iosGetXDirXYZFromMatrix(float* out, const Mat4& mat) {
    AOM_MOD_HOOK(iosGetXDirXYZFromMatrix, out, mat);
    out[0] = mat.m[0][0];
    out[1] = mat.m[0][1];
    out[2] = mat.m[0][2];
    out[3] = 0.0f;  // vsub.w vf4,vf4,vf4
}

// Exact port of iosGetYDirXYZFromMatrix (PREVIEW KERNEL 0x4000D290)
// UPGRADED: mods -- iosGetYDirXYZFromMatrix is hookable
//   Row 1 of mat as a full qword with w forced to 0 (`vsub.w` at 0x4000D294, then sqc2).
inline void iosGetYDirXYZFromMatrix(float* out, const Mat4& mat) {
    AOM_MOD_HOOK(iosGetYDirXYZFromMatrix, out, mat);
    out[0] = mat.m[1][0];
    out[1] = mat.m[1][1];
    out[2] = mat.m[1][2];
    out[3] = 0.0f;
}

// Exact port of iosInverseCurrentMatrix (PREVIEW KERNEL 0x4000C650): 18 instructions, frameless leaf,
// UPGRADED: mods -- iosInverseCurrentMatrix is hookable
inline void iosInverseCurrentMatrix() {
    AOM_MOD_HOOK(iosInverseCurrentMatrix);
    Mat4& m = getMatrixState().current;

    // vf14/15/16: the six off-diagonal elements, read before any write-back.
    const float n01 = m.m[1][0];  // vf14.y -> becomes m[0][1]
    const float n02 = m.m[2][0];  // vf14.z -> becomes m[0][2]
    const float n10 = m.m[0][1];  // vf15.x -> becomes m[1][0]
    const float n12 = m.m[2][1];  // vf15.z -> becomes m[1][2]
    const float n20 = m.m[0][2];  // vf16.x -> becomes m[2][0]
    const float n21 = m.m[1][2];  // vf16.y -> becomes m[2][1]

    // vf17 = (-t.x, -t.y, -t.z, 1). Computed at 0x4000C670 from the OLD row 3, which the
    // transpose below does not touch, so the ordering is immaterial here -- but it is the
    // binary's order.
    const float mx = -m.m[3][0];
    const float my = -m.m[3][1];
    const float mz = -m.m[3][2];

    m.m[0][1] = n01;
    m.m[0][2] = n02;  // vmove.yz vf1,vf14
    m.m[1][0] = n10;
    m.m[1][2] = n12;  // vmove.xz vf2,vf15
    m.m[2][0] = n20;
    m.m[2][1] = n21;  // vmove.xy vf3,vf16

    // vf4 = vf1*vf17.x + vf2*vf17.y + vf3*vf17.z + vf0*vf17.w, against the TRANSPOSED rows.
    for (int c = 0; c < 4; ++c) {
        m.m[3][c] = m.m[0][c] * mx + m.m[1][c] * my + m.m[2][c] * mz +
                    ((c == 3) ? 1.0f : 0.0f);  // vf0 = (0,0,0,1), scaled by vf17.w = 1
    }
}

// Exact port of matrixGaussianSolver (PREVIEW KERNEL 0x4000B568)
// Name invented: not in the binary
// UPGRADED: mods -- matrixGaussianSolver is hookable
// the anonymous KERNEL file-static at 0x4000B568 (extent 0x4000B568..0x4000BD9C,
inline void matrixGaussianSolver(int n, float* dst, const float* src) {
    AOM_MOD_HOOK(matrixGaussianSolver, n, dst, src);
    const int S = n + 1;  // s1/s2/s5/s6/s7 = 4*(n+1) bytes
    float arrA[20], arrB[20], arrC[20], arrD[20], arrF[20];
    float arrG[20], arrH[20], arrI[20], arrK[20];
    float vecE[4], vecJ[4];

    // 0x4000B654..0x4000B6B0 -- dst = 4x4 identity.
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (i != j) {
                dst[i * 4 + j] = 0.0f;  // 0x4000B684 sw zero, the taken bnel delay slot
            } else {
                dst[i * 4 + i] = 1.0f;  // 0x4000B688 swc1 1.0f, skipped when i != j
            }
        }
    }

    for (int k = 0; k < n; ++k) {      // 0x4000B6C0
        for (int r = 0; r < n; ++r) {  // 0x4000B6C8
            arrA[r * S + n] = dst[r * 4 + k];
        }
        for (int i = 0; i < n; ++i) {  // 0x4000B704
            for (int c = 0; c < n; ++c)
                arrA[i * S + c] = src[i * 4 + c];
        }

        for (int j = 0; j < n - 1; ++j) {  // 0x4000B75C
            for (int c = j; c <= n; ++c)   // 0x4000B7B0
                arrB[j * S + c] = ::vu0::ps2_div(arrA[j * S + c], arrA[j * S + j]);
            for (int c = j; c <= n; ++c)  // 0x4000B810
                arrA[j * S + c] = arrB[j * S + c];
            for (int i = j + 1; i < n; ++i)  // 0x4000B888
                for (int c = j; c <= n; ++c)
                    arrC[i * S + c] = arrA[i * S + j] * arrB[j * S + c];
            for (int i = j + 1; i < n; ++i)  // 0x4000B908
                for (int c = j; c <= n; ++c)
                    arrA[i * S + c] -= arrC[i * S + c];
        }

        for (int i = 0; i < n; ++i)  // 0x4000B978
            for (int c = 0; c <= n; ++c)
                arrD[i * S + c] = arrA[i * S + c];

        for (int i = 0; i < n; ++i) {  // 0x4000B9D8
            vecE[i] = arrD[i * S + n];
            for (int c = n - 1; c >= 0; --c)
                arrF[i * S + c + 1] = arrD[i * S + c];
            arrF[i * S + 0] = vecE[i];
        }

        for (int m = n - 1; m >= 1; --m) {    // 0x4000BA58
            for (int c = m + 1; c >= 0; --c)  // 0x4000BAA0
                arrG[m * S + c] = ::vu0::ps2_div(arrF[m * S + c], arrF[m * S + m + 1]);
            for (int c = m + 1; c >= 0; --c)  // 0x4000BAF8
                arrF[m * S + c] = arrG[m * S + c];
            for (int i = m - 1; i >= 0; --i)  // 0x4000BB70
                for (int c = m + 1; c >= 0; --c)
                    arrH[i * S + c] = arrF[i * S + m + 1] * arrG[m * S + c];
            for (int i = m - 1; i >= 0; --i)  // 0x4000BBE0
                for (int c = m + 1; c >= 0; --c)
                    arrF[i * S + c] -= arrH[i * S + c];
        }

        for (int i = 0; i < n; ++i)  // 0x4000BC48
            for (int c = 0; c <= n; ++c)
                arrI[i * S + c] = arrF[i * S + c];

        for (int i = 0; i < n; ++i) {  // 0x4000BCA0
            vecJ[i] = arrI[i * S + 0];
            for (int c = 0; c < n; ++c)
                arrK[i * S + c] = arrI[i * S + c + 1];
            arrK[i * S + n] = vecJ[i];
        }

        for (int r = 0; r < n; ++r)
            dst[r * 4 + k] = arrK[r * S + n];  // 0x4000BD38
    }
}

// Exact port of iosInverseMatrixPerfect (PREVIEW KERNEL 0x4000CA78)
// UPGRADED: mods -- iosInverseMatrixPerfect is hookable
inline void iosInverseMatrixPerfect(Mat4& out, const Mat4& in) {
    AOM_MOD_HOOK(iosInverseMatrixPerfect, out, in);
    matrixGaussianSolver(4, &out.m[0][0], &in.m[0][0]);
}

// Exact port of iosMmColToFvecMvec (PREVIEW KERNEL 0x4000D8E0)
// UPGRADED: mods -- iosMmColToFvecMvec is hookable
inline void iosMmColToFvecMvec(float* out, const uint8_t* color) {
    AOM_MOD_HOOK(iosMmColToFvecMvec, out, color);
    // @0x4000d8e8/ec: ld v0,0(a1); ld v1,8(a1) -- the two halves of the quadword at a1.
    // @0x4000d8f0-fc: it is stored to BOTH sp+0x20 and sp+0x00, but only sp+0x20 is read back
    // (@0x4000d900 lq v0,32(sp)), so the sp+0x00 pair is a dead store.
    const uint32_t* w = reinterpret_cast<const uint32_t*>(color);

    // @0x4000d904: MMI funct 0x3E, rd = rt = v0, sa = 8 -- PSRLW, a parallel LOGICAL right
    // shift of each 32-bit lane by 8.  @0x4000d910 (the jal's delay slot): sq v0,16(sp).
    const int32_t shifted[4] = {
        static_cast<int32_t>(w[0] >> 8),
        static_cast<int32_t>(w[1] >> 8),
        static_cast<int32_t>(w[2] >> 8),
        static_cast<int32_t>(w[3] >> 8),
    };

    iosITOF15Vector(out, shifted);
}

// Exact port of iosMulCurrentMatrixL (PREVIEW KERNEL 0x4000C508):
// UPGRADED: mods -- iosMulCurrentMatrixL is hookable
inline void iosMulCurrentMatrixL(const Mat4& input) {
    AOM_MOD_HOOK(iosMulCurrentMatrixL, input);
    auto& s = getMatrixState();
    Mat4 result;
    mat4Multiply(result, s.current, input);
    s.current = result;
}

// Exact port of iosMulCurrentMatrixR (PREVIEW KERNEL 0x4000C4A0)
// UPGRADED: mods -- iosMulCurrentMatrixR is hookable
//   current = INPUT x CURRENT: new row i = ACC chain vf1*in_i.x + vf2*in_i.y + vf3*in_i.z + vf4*in_i.w.
inline void iosMulCurrentMatrixR(const Mat4& input) {
    AOM_MOD_HOOK(iosMulCurrentMatrixR, input);
    namespace lane = ::vu0::detail_vu0;
    auto& s = getMatrixState();
    const __m128 r0 = _mm_loadu_ps(s.current.m[0]), r1 = _mm_loadu_ps(s.current.m[1]);
    const __m128 r2 = _mm_loadu_ps(s.current.m[2]), r3 = _mm_loadu_ps(s.current.m[3]);
    Mat4 result;
    for (int i = 0; i < 4; i++) {
        const float* in = input.m[i];
        _mm_storeu_ps(result.m[i],
                      lane::rows4(r0, r1, r2, r3, lane::bc(in[0]), lane::bc(in[1]), lane::bc(in[2]), lane::bc(in[3])));
    }
    s.current = result;
}

// Exact port of iosMulMvec (PREVIEW KERNEL 0x4000D468)
// UPGRADED: mods -- iosMulMvec is hookable
inline void iosMulMvec(int32_t* out, const int32_t* a, const int32_t* b) {
    AOM_MOD_HOOK(iosMulMvec, out, a, b);
    for (int i = 0; i < 4; i++) {
        out[i] = static_cast<int32_t>(static_cast<int64_t>(a[i]) * static_cast<int64_t>(b[i]));  // pmfhl.lw: low 32
    }
}

// Exact port of iosMulRotMatrixXInt16 (PREVIEW KERNEL 0x4000CEA0)
// UPGRADED: mods -- iosMulRotMatrixXInt16 is hookable
//   out = R * in, R = UnitMatrix with c at [1][1]/[2][2], s at [1][2], -s at [2][1]
//   (4000cf08..4000cf14), and the four vmula/vmadd rows at 4000cf38.. weight in's rows by R's.
//   The angle indexes the game's tables raw: no radian conversion.
inline void iosMulRotMatrixXInt16(Mat4& out, const Mat4& in, int16_t angle) {
    AOM_MOD_HOOK(iosMulRotMatrixXInt16, out, in, angle);
    const float c = iosGetTableCos(angle);  // 4000cec8 jal 0x40011580, f20
    const float s = iosGetTableSin(angle);  // 4000ced4 jal 0x40011530, f0
    Mat4 rot;
    std::memcpy(&rot, ::UnitMatrix, sizeof(rot));  // 4000cedc..4000cf00 lq/sq from 0x40032FB0
    rot.m[2][2] = c;
    rot.m[1][1] = c;
    rot.m[1][2] = s;
    rot.m[2][1] = -s;
    mat4Multiply(out, rot, in);
}

// Exact port of iosMulRotMatrixYInt16 (RETAIL KERNEL 0x4000D040)
// UPGRADED: mods -- iosMulRotMatrixYInt16 is hookable
//   Builds Y rotation from int16 angle, multiplies input matrix by rotation matrix.
//   Retail-only function (not present in preview build).
//   Uses table-based sin/cos and VU0 matrix multiply.
inline void iosMulRotMatrixYInt16(Mat4& out, const Mat4& in, int16_t angle) {
    AOM_MOD_HOOK(iosMulRotMatrixYInt16, out, in, angle);
    float c = iosGetTableCos(angle);
    float s = iosGetTableSin(angle);
    Mat4 rot = {{{c, 0.0f, -s, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {s, 0.0f, c, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
    mat4Multiply(out, in, rot);
}

// Exact port of iosMulRotMatrixZInt16 (RETAIL KERNEL 0x4000D148)
// UPGRADED: mods -- iosMulRotMatrixZInt16 is hookable
//   Builds Z rotation from int16 angle, multiplies input matrix by rotation matrix.
//   Retail-only function (not present in preview build).
//   Uses table-based sin/cos and VU0 matrix multiply.
inline void iosMulRotMatrixZInt16(Mat4& out, const Mat4& in, int16_t angle) {
    AOM_MOD_HOOK(iosMulRotMatrixZInt16, out, in, angle);
    // Get sin/cos from lookup tables (matches retail jal sequence)
    float c = iosGetTableCos(angle);  // RETAIL: jal 0x40011DD8
    float s = iosGetTableSin(angle);  // RETAIL: jal 0x40011D88

    // Build Z-axis rotation matrix (identity template loaded from 0x40035090)
    Mat4 rot = {{{c, s, 0.0f, 0.0f}, {-s, c, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};

    // Multiply: out = in × rot (RETAIL: VU0 macro ops at 0x4000D1C0-0x4000D21C)
    mat4Multiply(out, in, rot);
}

// Exact port of iosMvecAllOne (PREVIEW KERNEL 0x4000D358):
// UPGRADED: mods -- iosMvecAllOne is hookable
// UNRECOVERABLE: the POINTEE TYPE. The binary's `sq` is type-agnostic -- it stores sixteen
//   bytes and cannot tell you whether a0 addresses floats or ints. CHOICE: keep the existing
//   `float*` declaration (kernel_decls.h:3993) and write the bit pattern through it, so the
//   spelling stays stable for any future caller. Tie-breaker: the sibling iosMvecZero on the
//   same declaration writes bytes the same way.
inline void iosMvecAllOne(float* out) {
    AOM_MOD_HOOK(iosMvecAllOne, out);
    const uint32_t one = 0x00000001u;  // sq of (pceqw >> 31)
    std::memcpy(&out[0], &one, 4);
    std::memcpy(&out[1], &one, 4);
    std::memcpy(&out[2], &one, 4);
    std::memcpy(&out[3], &one, 4);
}

// Exact port of iosMvecAllOnes (PREVIEW KERNEL 0x4000D348):
// UPGRADED: mods -- iosMvecAllOnes is hookable
// UNRECOVERABLE: the POINTEE TYPE -- see iosMvecAllOne above; same choice, same tie-breaker.
inline void iosMvecAllOnes(float* out) {
    AOM_MOD_HOOK(iosMvecAllOnes, out);
    const uint32_t allBits = 0xFFFFFFFFu;  // sq of pceqw v0,zero,zero
    std::memcpy(&out[0], &allBits, 4);
    std::memcpy(&out[1], &allBits, 4);
    std::memcpy(&out[2], &allBits, 4);
    std::memcpy(&out[3], &allBits, 4);
}

// Exact port of iosMvecZero (PREVIEW KERNEL 0x4000D338):
// UPGRADED: mods -- iosMvecZero is hookable
inline void iosMvecZero(float* out) {
    AOM_MOD_HOOK(iosMvecZero, out);
    std::memset(out, 0, 16);
}

// Exact port of iosPopCurrentMatrix (PREVIEW KERNEL 0x4000BE20):
// UPGRADED: mods -- iosPopCurrentMatrix is hookable
inline void iosPopCurrentMatrix() {
    AOM_MOD_HOOK(iosPopCurrentMatrix);
    auto& s = getMatrixState();
    if (s.stackPtr > 0) {
        s.stackPtr--;
        s.current = s.stack[s.stackPtr];
    }
}

// Exact port of iosPushCurrentMatrix (PREVIEW KERNEL 0x4000BE08):
// UPGRADED: mods -- iosPushCurrentMatrix is hookable
inline void iosPushCurrentMatrix() {
    AOM_MOD_HOOK(iosPushCurrentMatrix);
    auto& s = getMatrixState();
    if (s.stackPtr < IOS_MATRIX_STACK_SIZE) {
        s.stack[s.stackPtr] = s.current;
        s.stackPtr++;
    }
}

// Exact port of iosRotCurrentMatrixX (PREVIEW KERNEL 0x4000C1D8)
// UPGRADED: mods -- iosRotCurrentMatrixX is hookable
//   current = rot * current (vf14..17 = rot rows, each dotted against vf1..vf4).
inline void iosRotCurrentMatrixX(float angle) {
    AOM_MOD_HOOK(iosRotCurrentMatrixX, angle);
    float sc[4];
    iosGetSinCosf(sc, angle);  // 4000c1e0 jal 0x40010DD8 -> { cos, sin, 0, 0 }
    const float c = sc[0], s = sc[1];
    Mat4 rot;
    iosUnitMatrix(rot);
    rot.m[1][1] = c;
    rot.m[1][2] = s;
    rot.m[2][1] = -s;
    rot.m[2][2] = c;
    iosMulCurrentMatrixR(rot);
}

// Exact port of iosRotCurrentMatrixY (PREVIEW KERNEL 0x4000C280)
// UPGRADED: mods -- iosRotCurrentMatrixY is hookable
inline void iosRotCurrentMatrixY(float angle) {
    AOM_MOD_HOOK(iosRotCurrentMatrixY, angle);
    float sc[4];
    iosGetSinCosf(sc, angle);  // 4000c288 jal 0x40010DD8 -> { cos, sin, 0, 0 }
    const float c = sc[0], s = sc[1];
    Mat4 rot;
    iosUnitMatrix(rot);
    rot.m[0][0] = c;
    rot.m[0][2] = -s;
    rot.m[2][0] = s;
    rot.m[2][2] = c;
    iosMulCurrentMatrixR(rot);
}

// Exact port of iosRotCurrentMatrixZ (PREVIEW KERNEL 0x4000C328)
// UPGRADED: mods -- iosRotCurrentMatrixZ is hookable
inline void iosRotCurrentMatrixZ(float angle) {
    AOM_MOD_HOOK(iosRotCurrentMatrixZ, angle);
    float sc[4];
    iosGetSinCosf(sc, angle);  // 4000c330 jal 0x40010DD8 -> { cos, sin, 0, 0 }
    const float c = sc[0], s = sc[1];
    Mat4 rot;
    iosUnitMatrix(rot);
    rot.m[0][0] = c;
    rot.m[0][1] = s;
    rot.m[1][0] = -s;
    rot.m[1][1] = c;
    iosMulCurrentMatrixR(rot);
}

// Exact port of iosRotMatrixX (PREVIEW KERNEL 0x4000CFA8)
// UPGRADED: mods -- iosRotMatrixX is hookable
//   The identity comes from UnitMatrix (0x40032FB0); the sine is iosGetAlignSinCosf's, not libm.
inline void iosRotMatrixX(Mat4& out, float angle) {
    AOM_MOD_HOOK(iosRotMatrixX, out, angle);
    float s, c;
    iosGetAlignSinCosf(angle, &s, &c);  // 4000cfb8 jal 0x40010DA0 -> [sin, cos] at sp
    iosUnitMatrix(out);
    out.m[1][2] = s;
    out.m[2][2] = c;
    out.m[1][1] = c;
    out.m[2][1] = -s;
}

// Exact port of iosRotMatrixY (PREVIEW KERNEL 0x4000D018)
// UPGRADED: mods -- iosRotMatrixY is hookable
// UNRECOVERABLE: the ORDER of `out` and `angle`.  a0 carries the matrix (four `sq` at
//   +0x00/+0x10/+0x20/+0x30) and f12 carries the angle (untouched, forwarded straight to
//   iosGetAlignSinCosf at 0x40010DA0); PS2 EABI draws GPR and FP argument registers from
//   INDEPENDENT pools, so (Mat4&, float) and (float, Mat4&) emit byte-identical PS2 code and
//   the disassembly cannot decide between them.  CHOICE: out-first, tie-broken on call-site
//   consistency -- every call site in the tree and both siblings (iosRotMatrixX 0x4000CFA8,
//   iosRotMatrixZ 0x4000D088) already use it.  The choice DOES change x64 codegen, so any new
//   declaration must match.  Six gamecore declarations had independently guessed angle-first
//   and were retired 2026-09-11.
inline void iosRotMatrixY(Mat4& out, float angle) {
    AOM_MOD_HOOK(iosRotMatrixY, out, angle);
    float s, c;
    iosGetAlignSinCosf(angle, &s, &c);  // 4000d028 jal 0x40010DA0 -> [sin, cos] at sp
    iosUnitMatrix(out);
    out.m[2][0] = s;
    out.m[2][2] = c;
    out.m[0][0] = c;
    out.m[0][2] = -s;
}

// Exact port of iosRotMatrixZ (PREVIEW KERNEL 0x4000D088)
// UPGRADED: mods -- iosRotMatrixZ is hookable
inline void iosRotMatrixZ(Mat4& out, float angle) {
    AOM_MOD_HOOK(iosRotMatrixZ, out, angle);
    float s, c;
    iosGetAlignSinCosf(angle, &s, &c);  // 4000d098 jal 0x40010DA0 -> [sin, cos] at sp
    iosUnitMatrix(out);
    out.m[0][1] = s;
    out.m[1][1] = c;
    out.m[0][0] = c;
    out.m[1][0] = -s;
}

inline void iosRotTransCurrentMatrix(float rx, float ry, float rz, float tx, float ty, float tz) {
    iosRotCurrentMatrixZ(rz);
    iosRotCurrentMatrixY(ry);
    iosRotCurrentMatrixX(rx);
    // Apply translation to current matrix row 3
    auto& s = getMatrixState();
    s.current.m[3][0] += tx;
    s.current.m[3][1] += ty;
    s.current.m[3][2] += tz;
}

// Exact port of iosRotTransPersCurrentMatrix (PREVIEW KERNEL 0x4000C5A0)
// UPGRADED: mods -- iosRotTransPersCurrentMatrix is hookable
//   r = v * current, then `vdiv Q,vf0w,vf10w` / `vmulq.xyz` (0x4000C5B4..BC): xyz divided by r.w,
//   r.w stored as is.
inline void iosRotTransPersCurrentMatrix(float* out, const float* v) {
    AOM_MOD_HOOK(iosRotTransPersCurrentMatrix, out, v);
    const Mat4& m = getMatrixState().current;
    const float x = v[0], y = v[1], z = v[2], w = v[3];
    float r[4];
    for (int k = 0; k < 4; ++k)
        r[k] = m.m[0][k] * x + m.m[1][k] * y + m.m[2][k] * z + m.m[3][k] * w;
    const float q = vu0::vdiv(1.0f, r[3]);
    out[0] = r[0] * q;
    out[1] = r[1] * q;
    out[2] = r[2] * q;
    out[3] = r[3];
}

// Exact port of iosScaleCurrentMatrix (PREVIEW KERNEL 0x4000C3D0)
// UPGRADED: mods -- iosScaleCurrentMatrix is hookable
inline void iosScaleCurrentMatrix(float sx, float sy, float sz) {
    AOM_MOD_HOOK(iosScaleCurrentMatrix, sx, sy, sz);
    auto& s = getMatrixState();
    for (int j = 0; j < 4; j++) {
        s.current.m[0][j] *= sx;
        s.current.m[1][j] *= sy;
        s.current.m[2][j] *= sz;
    }
}

// Exact port of iosScaleMatrix (PREVIEW KERNEL 0x4000CE70).
// UPGRADED: mods -- iosScaleMatrix is hookable
inline void iosScaleMatrix(float* out, float sx, float sy, float sz) {
    AOM_MOD_HOOK(iosScaleMatrix, out, sx, sy, sz);
    // 4000ce70-8c: build the 4x4 identity out of vf0 and three vmr32 rotations.
    out[0] = 1.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 0.0f;
    out[4] = 0.0f;
    out[5] = 1.0f;
    out[6] = 0.0f;
    out[7] = 0.0f;
    out[8] = 0.0f;
    out[9] = 0.0f;
    out[10] = 1.0f;
    out[11] = 0.0f;
    out[12] = 0.0f;
    out[13] = 0.0f;
    out[14] = 0.0f;
    out[15] = 1.0f;
    // 4000ce90 / 94 / 9c: overwrite the diagonal (byte offsets 40 / 0 / 20).
    out[10] = sz;
    out[0] = sx;
    out[5] = sy;
}

// Exact port of iosScaleMatrixV (PREVIEW KERNEL 0x4000CAA0).
// UPGRADED: mods -- iosScaleMatrixV is hookable
inline void iosScaleMatrixV(Mat4& out, const Mat4& in, const float* scale) {
    AOM_MOD_HOOK(iosScaleMatrixV, out, in, scale);
    // 4000caa0-ac: lqc2 vf14..vf17 -- every row is read before the first sqc2, so a call
    // with out aliasing in (lineObjectFlip's bit-33 path does exactly that) is well defined.
    Mat4 t = in;
    const float sx = scale[0];
    const float sy = scale[1];
    const float sz = scale[2];
    // 4000cab4/b8/bc: vmulbc DEST=.xyzw -- all four components of rows 0/1/2.
    for (int j = 0; j < 4; ++j) {
        t.m[0][j] *= sx;
        t.m[1][j] *= sy;
        t.m[2][j] *= sz;
    }
    // 4000cac0-cc: sqc2 vf14..vf17,0/16/32/48(a0).  vf17 (row 3) was never multiplied.
    out = t;
}

// Exact port of iosScaleNormalLightMatrix (PREVIEW KERNEL 0x4000CD30)
// UPGRADED: mods -- iosScaleNormalLightMatrix is hookable
//   row i.xyz *= scale[i] for rows 0..2; the dest mask is .xyz (0x4000CD44 4bdcc618), so each
//   row's w lane and all of row 3 pass through.  Every row is loaded before the first store.
inline void iosScaleNormalLightMatrix(Mat4& out, const Mat4& in, const float* scale) {
    AOM_MOD_HOOK(iosScaleNormalLightMatrix, out, in, scale);
    Mat4 t = in;
    for (int j = 0; j < 3; j++) {
        t.m[0][j] *= scale[0];
        t.m[1][j] *= scale[1];
        t.m[2][j] *= scale[2];
    }
    out = t;
}

// Exact port of iosSetCameraMatrix (PREVIEW KERNEL 0x4000CB18)
// 4-arg lookAt form (preview KERNEL 0x4000CB18..0x4000CC34,
// UPGRADED: mods -- iosSetCameraMatrix is hookable
inline void iosSetCameraMatrix(float* out, const float* eye, const float* fwd, const float* up) {
    AOM_MOD_HOOK(iosSetCameraMatrix, out, eye, fwd, up);
    // right = normalize(cross(up, fwd))   (vf5=up, vf6=fwd; vopmula/vopmsub -> up×fwd)
    float rx = up[1] * fwd[2] - up[2] * fwd[1];
    float ry = up[2] * fwd[0] - up[0] * fwd[2];
    float rz = up[0] * fwd[1] - up[1] * fwd[0];
    const float rq = vu0::vrsqrt(1.0f, rx * rx + ry * ry + rz * rz);  // 0x4000CB6C vrsqrt / vmulq.xyz
    rx *= rq;
    ry *= rq;
    rz *= rq;

    // fwd normalized
    float fx = fwd[0], fy = fwd[1], fz = fwd[2];
    const float fq = vu0::vrsqrt(1.0f, fx * fx + fy * fy + fz * fz);  // 0x4000CB94 vrsqrt / vmulq.xyz
    fx *= fq;
    fy *= fq;
    fz *= fq;

    // up' = cross(normFwd, right)
    float ux = fy * rz - fz * ry;
    float uy = fz * rx - fx * rz;
    float uz = fx * ry - fy * rx;

    // Transposed basis: rows0-2 hold (right,up',fwd) as COLUMNS (matches the
    // pextlw/pcpyld transpose at 0x4000cbe4-0x4000cc0c). Row3 = -(basis·eye).
    out[0] = rx;
    out[1] = ux;
    out[2] = fx;
    out[3] = 0.0f;
    out[4] = ry;
    out[5] = uy;
    out[6] = fy;
    out[7] = 0.0f;
    out[8] = rz;
    out[9] = uz;
    out[10] = fz;
    out[11] = 0.0f;
    out[12] = -(rx * eye[0] + ry * eye[1] + rz * eye[2]);
    out[13] = -(ux * eye[0] + uy * eye[1] + uz * eye[2]);
    out[14] = -(fx * eye[0] + fy * eye[1] + fz * eye[2]);
    // 0x4000CC2C `sqc2 vf1,48(a0)`: vf1.w was never written after the eye quad was loaded --
    // `vsub.xyz`/`vmaddbc.xyz` touch x/y/z only -- so the stored w is the EYE's w.
    out[15] = eye[3];
}

// Exact port of iosSetCurrentMatrix (PREVIEW KERNEL 0x4000C488):
// UPGRADED: mods -- iosSetCurrentMatrix is hookable
inline void iosSetCurrentMatrix(const Mat4& mat) {
    AOM_MOD_HOOK(iosSetCurrentMatrix, mat);
    getMatrixState().current = mat;
}

// Exact port of iosSetTransCurrentMatrix (PREVIEW KERNEL 0x4000C068)
// UPGRADED: mods -- iosSetTransCurrentMatrix is hookable
//   `lqc2 vf8,0(a0)` / `vmove.xyzw vf4,vf8`: only the translation row changes, and it takes the
//   FIRST qword at a0 (the same convention as iosTransCurrentMatrix, 0x4000C048).
inline void iosSetTransCurrentMatrix(const Mat4& mat) {
    AOM_MOD_HOOK(iosSetTransCurrentMatrix, mat);
    Mat4& cur = getMatrixState().current;
    cur.m[3][0] = mat.m[0][0];
    cur.m[3][1] = mat.m[0][1];
    cur.m[3][2] = mat.m[0][2];
    cur.m[3][3] = mat.m[0][3];
}

// Exact port of iosTransCurrentMatrix (PREVIEW KERNEL 0x4000C048)
// UPGRADED: mods -- iosTransCurrentMatrix is hookable
//   Reads only the first qword at a0, and ignores its w: row3 += t.x*row0 + t.y*row1 + t.z*row2.
inline void iosTransCurrentMatrix(const Mat4& mat) {
    AOM_MOD_HOOK(iosTransCurrentMatrix, mat);
    namespace lane = ::vu0::detail_vu0;
    Mat4& m = getMatrixState().current;
    const float* t = &mat.m[0][0];
    _mm_storeu_ps(m.m[3],
                  lane::rows4(_mm_loadu_ps(m.m[0]), _mm_loadu_ps(m.m[1]), _mm_loadu_ps(m.m[2]), _mm_loadu_ps(m.m[3]),
                              lane::bc(t[0]), lane::bc(t[1]), lane::bc(t[2]), lane::bc(1.0f)));
}

// Replaces iosTransGP (0x40015BF0): trigger GS path transfer
// PS2: kicks DMA for GS drawing path, invokes gpFinishFunc on completion.
// PC: invoke the callback directly (bgfx rendering is synchronous).
inline void iosTransGP() {
    auto& s = getDLState();
    if (s.gpFinishFunc)
        s.gpFinishFunc();
}

// Name invented: not in the binary
inline void transformVec4ByCurrentMatrix(float* out, const float* in) {
    const auto& m = getMatrixState().current;
    for (int j = 0; j < 4; j++) {
        out[j] = m.m[0][j] * in[0] + m.m[1][j] * in[1] + m.m[2][j] * in[2] + m.m[3][j] * in[3];
    }
}

// Exact port of iosTransMatrix (PREVIEW KERNEL 0x4000CDA0)
// UPGRADED: mods -- iosTransMatrix is hookable
//   out = in, then out row 3 = vec * in (0x4000CDDC..EC), vec's own w included -- the pointer
//   twin of iosTransMatrixF (0x4000CDF8), which builds (x, y, z, 1.0f) on the stack.
inline void iosTransMatrix(Mat4& out, const Mat4& in, const float* vec) {
    AOM_MOD_HOOK(iosTransMatrix, out, in, vec);
    const Mat4 src = in;
    out = src;
    const float x = vec[0], y = vec[1], z = vec[2], w = vec[3];
    for (int j = 0; j < 4; j++)
        out.m[3][j] = src.m[0][j] * x + src.m[1][j] * y + src.m[2][j] * z + src.m[3][j] * w;
}

// Exact port of iosTransMatrixF (PREVIEW KERNEL 0x4000CDF8)
// UPGRADED: mods -- iosTransMatrixF is hookable
inline void iosTransMatrixF(Mat4& out, const Mat4& in, float x, float y, float z) {
    AOM_MOD_HOOK(iosTransMatrixF, out, in, x, y, z);
    const float vec[4] = {x, y, z, 1.0f};
    out = in;
    // vf14..vf17 are all loaded before the single sqc2, so a0 == a1 (a live call shape) must
    // still see the ORIGINAL row 3 -- accumulate into a temp, exactly as the ACC does.
    float row3[4];
    for (int j = 0; j < 4; j++) {
        row3[j] = in.m[0][j] * vec[0] + in.m[1][j] * vec[1] + in.m[2][j] * vec[2] + in.m[3][j] * vec[3];
    }
    for (int j = 0; j < 4; j++)
        out.m[3][j] = row3[j];
}

// Exact port of iosTransposeCurrentMatrix (PREVIEW KERNEL 0x4000C5D0).
// UPGRADED: mods -- iosTransposeCurrentMatrix is hookable
inline void iosTransposeCurrentMatrix() {
    AOM_MOD_HOOK(iosTransposeCurrentMatrix);
    Mat4& m = getMatrixState().current;
    Mat4 tmp;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            tmp.m[i][j] = m.m[j][i];
    m = tmp;
}

// Exact port of iosTransposeMatrix (PREVIEW KERNEL 0x4000C9C0)
// UPGRADED: mods -- iosTransposeMatrix is hookable
//   a0 = out, a1 = in: all four rows are loaded (lq 0..48(a1)) before the first store, so
//   out == in is well defined.
inline void iosTransposeMatrix(Mat4& out, const Mat4& in) {
    AOM_MOD_HOOK(iosTransposeMatrix, out, in);
    Mat4 tmp;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            tmp.m[i][j] = in.m[j][i];
    out = tmp;
}

// Exact port of iosTransposeRotationCurrentMatrix (PREVIEW KERNEL 0x4000C620).
// UPGRADED: mods -- iosTransposeRotationCurrentMatrix is hookable
inline void iosTransposeRotationCurrentMatrix() {
    AOM_MOD_HOOK(iosTransposeRotationCurrentMatrix);
    auto& m = getMatrixState().current;
    std::swap(m.m[0][1], m.m[1][0]);
    std::swap(m.m[0][2], m.m[2][0]);
    std::swap(m.m[1][2], m.m[2][1]);
}

// Exact port of iosUnitCurrentMatrix (PREVIEW KERNEL 0x4000BDF0):
// UPGRADED: mods -- iosUnitCurrentMatrix is hookable
inline void iosUnitCurrentMatrix() {
    AOM_MOD_HOOK(iosUnitCurrentMatrix);
    iosUnitMatrix(getMatrixState().current);
}

// Exact port of iosUnitMatrix (PREVIEW KERNEL 0x4000C970):
// UPGRADED: mods -- iosUnitMatrix is hookable
inline void iosUnitMatrix(Mat4& mat) {
    AOM_MOD_HOOK(iosUnitMatrix, mat);
    std::memset(&mat, 0, sizeof(Mat4));
    mat.m[0][0] = 1.0f;
    mat.m[1][1] = 1.0f;
    mat.m[2][2] = 1.0f;
    mat.m[3][3] = 1.0f;
}

// Exact port of iosUnitRotation (PREVIEW KERNEL 0x4000C998):
// UPGRADED: mods -- iosUnitRotation is hookable
inline void iosUnitRotation(Mat4& mat) {
    AOM_MOD_HOOK(iosUnitRotation, mat);
    mat.m[0][0] = 1.0f;
    mat.m[0][1] = 0.0f;
    mat.m[0][2] = 0.0f;
    mat.m[0][3] = 0.0f;
    mat.m[1][0] = 0.0f;
    mat.m[1][1] = 1.0f;
    mat.m[1][2] = 0.0f;
    mat.m[1][3] = 0.0f;
    mat.m[2][0] = 0.0f;
    mat.m[2][1] = 0.0f;
    mat.m[2][2] = 1.0f;
    mat.m[2][3] = 0.0f;
}

}  // namespace kernel

// Exact port of iosInverseMatrix (PREVIEW KERNEL 0x4000CA08)
// UPGRADED: mods -- iosInverseMatrix is hookable
//   Rigid inverse: rows 0..2 = transpose(in.R) with w = 0; row 3 = (0,0,0,in[15]) - R^T*in.t.
//   All loads precede the stores, so out == in is safe. 4000ca5c `vsub.xyz vf1,vf9,vf1` is
//   0 - x, not -x: a zero sum stores +0.
void iosInverseMatrix(uint8_t* dst, const uint8_t* src) {
    AOM_MOD_HOOK(iosInverseMatrix, dst, src);
    float m[16];
    std::memcpy(m, src, 64);
    float* out = reinterpret_cast<float*>(dst);
    const float tx = m[12], ty = m[13], tz = m[14], tw = m[15];
    const float ix = m[0] * tx + m[1] * ty + m[2] * tz;
    const float iy = m[4] * tx + m[5] * ty + m[6] * tz;
    const float iz = m[8] * tx + m[9] * ty + m[10] * tz;
    out[0] = m[0];
    out[1] = m[4];
    out[2] = m[8];
    out[3] = 0.0f;
    out[4] = m[1];
    out[5] = m[5];
    out[6] = m[9];
    out[7] = 0.0f;
    out[8] = m[2];
    out[9] = m[6];
    out[10] = m[10];
    out[11] = 0.0f;
    out[12] = 0.0f - ix;
    out[13] = 0.0f - iy;
    out[14] = 0.0f - iz;
    out[15] = tw;
}
