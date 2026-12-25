#pragma once

#include <cmath>
#include <cstdint>

namespace math {

// Forward declare Vec3 so Vec4 can reference it
struct Vec3;

// Matches PS2 VU register layout: 4 floats, 16-byte aligned
// This is THE vector type used by all KERNEL.XFF functions.
struct alignas(16) Vec4 {
    float x, y, z, w;

    Vec4() : x(0), y(0), z(0), w(0) {}
    Vec4(float x_, float y_, float z_, float w_ = 0.0f) : x(x_), y(y_), z(z_), w(w_) {}
    inline Vec4(Vec3 v, float w_ = 0.0f);  // defined after Vec3
    inline Vec3 xyz() const;               // defined after Vec3

    // VU0 vadd
    Vec4 operator+(Vec4 b) const { return {x + b.x, y + b.y, z + b.z, w + b.w}; }
    // VU0 vsub
    Vec4 operator-(Vec4 b) const { return {x - b.x, y - b.y, z - b.z, w - b.w}; }
    // VU0 vmul (component-wise)
    Vec4 operator*(Vec4 b) const { return {x * b.x, y * b.y, z * b.z, w * b.w}; }
    // Scalar multiply (vmulbc with broadcast)
    Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
    Vec4 operator/(float s) const {
        float inv = ::vu0::ps2_div(1.0f, s);
        return {x * inv, y * inv, z * inv, w * inv};
    }
    Vec4 operator-() const { return {-x, -y, -z, -w}; }

    Vec4& operator+=(Vec4 b) {
        x += b.x;
        y += b.y;
        z += b.z;
        w += b.w;
        return *this;
    }
    Vec4& operator-=(Vec4 b) {
        x -= b.x;
        y -= b.y;
        z -= b.z;
        w -= b.w;
        return *this;
    }
    Vec4& operator*=(float s) {
        x *= s;
        y *= s;
        z *= s;
        w *= s;
        return *this;
    }

    // Dot product XYZ (ignoring W) -- used by most KERNEL math
    float dot3(Vec4 b) const { return x * b.x + y * b.y + z * b.z; }
    // Dot product XYZW -- quaternion ops
    float dot4(Vec4 b) const { return x * b.x + y * b.y + z * b.z + w * b.w; }

    // Cross product XYZ -- matches VU0 vopmula/vopmsub sequence
    Vec4 cross3(Vec4 b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x, 0.0f}; }

    // Length XYZ -- matches VU0 vmul+vmadd+vmadd -> vsqrt
    float length3() const { return ::vu0::ps2_sqrt(x * x + y * y + z * z); }
    float lengthSq3() const { return x * x + y * y + z * z; }

    // Normalize XYZ -- matches VU0 vrsqrt sequence
    // PS2 rsqrt(0) → inf, inf*0 = 0 on EE FPU. We check lenSq <= 0.
    Vec4 normalized3() const {
        float lenSq = x * x + y * y + z * z;
        if (lenSq <= 0.0f)
            return {0, 0, 0, 0};
        float inv = ::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq));
        return {x * inv, y * inv, z * inv, 0.0f};
    }

    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    const float* data() const { return &x; }
    float* data() { return &x; }

    static Vec4 zero() { return {0, 0, 0, 0}; }
};

inline Vec4 operator*(float s, Vec4 v) {
    return v * s;
}

// NOT from the original binary — port-only type for API boundaries.
// The PS2 uses Vec4 (quadword) for all 3D data. Vec3 is a narrower view
// used in ported struct fields where the original stores 3 floats.
struct Vec3 {
    float x = 0, y = 0, z = 0;

    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(Vec3 b) {
        x += b.x;
        y += b.y;
        z += b.z;
        return *this;
    }
    Vec3& operator*=(float s) {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    float length() const { return ::vu0::ps2_sqrt(x * x + y * y + z * z); }
    float lengthSq() const { return x * x + y * y + z * z; }
    float dot(Vec3 b) const { return x * b.x + y * b.y + z * b.z; }
    Vec3 cross(Vec3 b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    Vec3 normalized() const {
        float lenSq = x * x + y * y + z * z;
        if (lenSq <= 0.0f)
            return {};
        return *this * (::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq)));
    }

    // Convert to/from Vec4
    Vec4 toVec4(float w = 0.0f) const { return {x, y, z, w}; }
    static Vec3 fromVec4(Vec4 v) { return {v.x, v.y, v.z}; }

    static Vec3 zero() { return {0, 0, 0}; }
};

inline Vec4::Vec4(Vec3 v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
inline Vec3 Vec4::xyz() const {
    return {x, y, z};
}

}  // namespace math
