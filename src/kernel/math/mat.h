#pragma once

#include "vec.h"

namespace math {

// Matches PS2 VU0 matrix layout: 4 rows × 4 floats, 16-byte aligned rows.
// Row-major: m[row][col]. Row 0-2 = rotation, Row 3 = translation.
struct Mat4 {
    float m[4][4] = {};

    // Matches iosUnitCurrentMatrix (0x4000BDF0) / iosUnitMatrix (0x4000C970):
    //   Sets all diagonal elements to 1.0, rest to 0.0.
    Mat4() { setIdentity(); }

    void setIdentity() {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                m[i][j] = (i == j) ? 1.0f : 0.0f;
    }

    // Matches iosMulCurrentMatrixR (0x4000C4A0):
    //   VU0 4x4 matrix multiply (vmula/vmadd pattern across 4 rows).
    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) {
                r.m[i][j] = 0;
                for (int k = 0; k < 4; ++k)
                    r.m[i][j] += m[i][k] * b.m[k][j];
            }
        return r;
    }

    // Matches iosApplyCurrentMatrix (0x4000C560):
    //   VU0 mat4×vec4 (vmulabc/vmaddabc/vmaddabc/vmaddbc pattern).
    Vec4 operator*(Vec4 v) const {
        return {
            m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z + m[3][0] * v.w,
            m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z + m[3][1] * v.w,
            m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z + m[3][2] * v.w,
            m[0][3] * v.x + m[1][3] * v.y + m[2][3] * v.z + m[3][3] * v.w,
        };
    }

    const float* data() const { return &m[0][0]; }
};

}  // namespace math
