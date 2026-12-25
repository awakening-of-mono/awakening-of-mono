#pragma once

#include "vec.h"
#include "mat.h"
#include "../kernel_decls.h"

namespace math {

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;

    Quat() = default;
    Quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}

    static Quat identity() { return {0, 0, 0, 1}; }

    static Quat fromAxisAngle(Vec3 axis, float angle) {
        float sc[4];
        ::kernel::iosGetSinCosf(sc, angle * 0.5f);  // -> { cos, sin, 0, 0 }
        const float s = sc[1];
        return {axis.x * s, axis.y * s, axis.z * s, sc[0]};
    }

    // Matches MultiCurrentQuaternion (KERNEL 0x4000F518) Hamilton product.
    // VU0 pattern: vmul+vaddbc+vsubbc(dot), vmulbc.w×2(scalar), vopmula/vopmsub(cross).
    // Verified against dormin qmul reference — standard Hamilton a*b.
    Quat operator*(Quat b) const {
        return {
            w * b.x + x * b.w + y * b.z - z * b.y,
            w * b.y - x * b.z + y * b.w + z * b.x,
            w * b.z + x * b.y - y * b.x + z * b.w,
            w * b.w - x * b.x - y * b.y - z * b.z,
        };
    }

    // VU0 normalize pattern: rsqrt(dot(q,q)), multiply. No epsilon check —
    // PS2 rsqrt(0) returns infinity, which multiplied by 0 = 0 on EE FPU.
    Quat normalized() const {
        float lenSq = x * x + y * y + z * z + w * w;
        if (lenSq <= 0.0f)
            return identity();
        float inv = ::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq));
        return {x * inv, y * inv, z * inv, w * inv};
    }

    // VU0 inline pattern: negate xyz, keep w. Used by qconjugate
    // and internally by rotate(). No standalone KERNEL symbol — inlined in VU0.
    Quat conjugate() const { return {-x, -y, -z, w}; }

    Quat inverted() const { return {-x, -y, -z, -w}; }

    // VU0 inline pattern: q*p*conj(q) rotation.
    // No standalone KERNEL symbol — appears as inlined VU0 quat multiply sequences.
    Vec3 rotate(Vec3 v) const {
        Quat p(v.x, v.y, v.z, 0);
        Quat r = *this * p * conjugate();
        return {r.x, r.y, r.z};
    }

    // VU0 quat→matrix pattern (vopmula/vmadd/vmove). Used internally by
    // GetQuaternionByAxisDirZY and GetInverseMatrixFromQuaternionPos.
    // Matches the VU0 sequence at multiple KERNEL addresses (inlined, not a function).
    Mat4 toMatrix() const {
        float xx = x * x, yy = y * y, zz = z * z;
        float xy = x * y, xz = x * z, yz = y * z;
        float wx = w * x, wy = w * y, wz = w * z;
        Mat4 m;
        m.m[0][0] = 1 - 2 * (yy + zz);
        m.m[0][1] = 2 * (xy + wz);
        m.m[0][2] = 2 * (xz - wy);
        m.m[1][0] = 2 * (xy - wz);
        m.m[1][1] = 1 - 2 * (xx + zz);
        m.m[1][2] = 2 * (yz + wx);
        m.m[2][0] = 2 * (xz + wy);
        m.m[2][1] = 2 * (yz - wx);
        m.m[2][2] = 1 - 2 * (xx + yy);
        return m;
    }

    // VU0 inline pattern: vmul + vaddbc sum. No standalone KERNEL symbol.
    float dot(Quat b) const { return x * b.x + y * b.y + z * b.z + w * b.w; }
};

inline Quat stabilizeToY(Quat q) {
    float lenSq = q.y * q.y + q.w * q.w;
    if (lenSq <= 0.0f)
        return Quat::identity();
    float inv = ::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq));
    return {0, q.y * inv, 0, q.w * inv};
}

}  // namespace math
