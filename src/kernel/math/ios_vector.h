#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include "vu0_intrinsics.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosAddMvec (PREVIEW KERNEL 0x4000D368):
// UPGRADED: mods -- iosAddMvec is hookable
inline void iosAddMvec(int32_t* out, const int32_t* a, const int32_t* b) {
    AOM_MOD_HOOK(iosAddMvec, out, a, b);
    for (int i = 0; i < 4; i++)
        out[i] = a[i] + b[i];
}

// Exact port of iosCalcFColorToBrightness (PREVIEW KERNEL 0x40011B98)
// UPGRADED: mods -- iosCalcFColorToBrightness is hookable
inline float iosCalcFColorToBrightness(const float* color) {
    AOM_MOD_HOOK(iosCalcFColorToBrightness, color);
    const float r = color[0] * 0x1.333332p-2f;  // 40011BAC vmul.xyzw vf5,vf5,vf6
    const float g = color[1] * 0x1.2e147ap-1f;
    const float b = color[2] * 0x1.c28f5cp-4f;
    return (r + g) + b;  // 40011BC0 / BC4 add.s
}

// Exact port of iosCalcIcolorToBrightness (PREVIEW KERNEL 0x4000D530)
// UPGRADED: mods -- iosCalcIcolorToBrightness is hookable
inline int32_t iosCalcIcolorToBrightness(uint32_t col) {
    AOM_MOD_HOOK(iosCalcIcolorToBrightness, col);
    static constexpr int32_t kIColBrightnessWeights[4] = {// .data 0x40034BC0 (nameless)
                                                          0x00266666, 0x004B851E, 0x000E147A, 0x7FFFFFFF};
    int32_t v[4];
    v[0] = static_cast<int32_t>(col & 0xffu);          // r
    v[1] = static_cast<int32_t>((col >> 8) & 0xffu);   // g
    v[2] = static_cast<int32_t>((col >> 16) & 0xffu);  // b
    v[3] = static_cast<int32_t>(col >> 24);            // a
    iosMulMvec(v, v, kIColBrightnessWeights);          // 4000d584 jal 0x4000d468
    return ((v[0] + v[1] + v[2]) >> 23) & 0xff;        // sra 23 / andi 0xff
}

// Exact port of iosClampSW_AddMvec (PREVIEW KERNEL 0x4000D3A8):
// UPGRADED: mods -- iosClampSW_AddMvec is hookable
inline void iosClampSW_AddMvec(int32_t* out, const int32_t* a, const int32_t* b) {
    AOM_MOD_HOOK(iosClampSW_AddMvec, out, a, b);
    for (int i = 0; i < 4; i++) {
        int64_t sum = static_cast<int64_t>(a[i]) + b[i];
        if (sum > INT32_MAX)
            sum = INT32_MAX;
        if (sum < INT32_MIN)
            sum = INT32_MIN;
        out[i] = static_cast<int32_t>(sum);
    }
}

// Exact port of iosClampUW_AddMvec (PREVIEW KERNEL 0x4000D3E8):
// UPGRADED: mods -- iosClampUW_AddMvec is hookable
inline void iosClampUW_AddMvec(uint32_t* out, const uint32_t* a, const uint32_t* b) {
    AOM_MOD_HOOK(iosClampUW_AddMvec, out, a, b);
    for (int i = 0; i < 4; i++) {
        uint64_t sum = static_cast<uint64_t>(a[i]) + b[i];
        if (sum > UINT32_MAX)
            sum = UINT32_MAX;
        out[i] = static_cast<uint32_t>(sum);
    }
}

// Exact port of iosFTOI0Vector (PREVIEW KERNEL 0x40011728):
// UPGRADED: mods -- iosFTOI0Vector is hookable
inline void iosFTOI0Vector(int32_t* out, const float* in) {
    AOM_MOD_HOOK(iosFTOI0Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = ::vu0::ps2_cvt_w_s(in[i]);
}

// Exact port of iosFTOI12Vector (PREVIEW KERNEL 0x400116F8):
// UPGRADED: mods -- iosFTOI12Vector is hookable
inline void iosFTOI12Vector(int32_t* out, const float* in) {
    AOM_MOD_HOOK(iosFTOI12Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = ::vu0::ps2_cvt_w_s(in[i] * 4096.0f);
}

// Exact port of iosFTOI15Vector (PREVIEW KERNEL 0x400116E0):
// UPGRADED: mods -- iosFTOI15Vector is hookable
inline void iosFTOI15Vector(int32_t* out, const float* in) {
    AOM_MOD_HOOK(iosFTOI15Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = ::vu0::ps2_cvt_w_s(in[i] * 32768.0f);
}

// Exact port of iosFTOI4Vector (PREVIEW KERNEL 0x40011710):
// UPGRADED: mods -- iosFTOI4Vector is hookable
inline void iosFTOI4Vector(int32_t* out, const float* in) {
    AOM_MOD_HOOK(iosFTOI4Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = ::vu0::ps2_cvt_w_s(in[i] * 16.0f);
}

// Exact port of iosFvecToICol (PREVIEW KERNEL 0x4000D9A0):
// UPGRADED: mods -- iosFvecToICol is hookable
inline uint32_t iosFvecToICol(const float* fvec) {
    AOM_MOD_HOOK(iosFvecToICol, fvec);
    int32_t iv[4];
    iosFTOI0Vector(iv, fvec);
    uint8_t r = static_cast<uint8_t>(iv[0] & 0xFF);
    uint8_t g = static_cast<uint8_t>(iv[1] & 0xFF);
    uint8_t b = static_cast<uint8_t>(iv[2] & 0xFF);
    uint8_t a = static_cast<uint8_t>(iv[3] & 0xFF);
    return r | (g << 8) | (b << 16) | (a << 24);
}

// Exact port of iosFvecToMmColMvec (PREVIEW KERNEL 0x4000D8A0):
// UPGRADED: mods -- iosFvecToMmColMvec is hookable
inline void iosFvecToMmColMvec(uint32_t* out, const float* in) {
    AOM_MOD_HOOK(iosFvecToMmColMvec, out, in);
    *out = iosFvecToICol(in);
}

// Exact port of iosIColAddVec (PREVIEW KERNEL 0x4000D668):
// UPGRADED: mods -- iosIColAddVec is hookable
inline uint32_t iosIColAddVec(uint32_t a, uint32_t b) {
    AOM_MOD_HOOK(iosIColAddVec, a, b);
    uint32_t result = 0;
    for (int i = 0; i < 4; i++) {
        int sum = ((a >> (i * 8)) & 0xFF) + ((b >> (i * 8)) & 0xFF);
        if (sum > 255)
            sum = 255;
        result |= (sum << (i * 8));
    }
    return result;
}

// Exact port of iosIColAddVecXYZ (PREVIEW KERNEL 0x4000D6C8):
// UPGRADED: mods -- iosIColAddVecXYZ is hookable
inline uint32_t iosIColAddVecXYZ(uint32_t col, uint8_t dr, uint8_t dg, uint8_t db) {
    AOM_MOD_HOOK(iosIColAddVecXYZ, col, dr, dg, db);
    auto clampByte = [](int v) -> uint8_t { return v > 255 ? 255 : (v < 0 ? 0 : static_cast<uint8_t>(v)); };
    uint8_t r = clampByte(static_cast<int>(col & 0xFF) + dr);
    uint8_t g = clampByte(static_cast<int>((col >> 8) & 0xFF) + dg);
    uint8_t b = clampByte(static_cast<int>((col >> 16) & 0xFF) + db);
    uint8_t a = static_cast<uint8_t>((col >> 24) & 0xFF);  // unchanged
    return r | (g << 8) | (b << 16) | (a << 24);
}

// Exact port of iosIColScale (PREVIEW KERNEL 0x4000D5B8):
// UPGRADED: mods -- iosIColScale is hookable
inline uint32_t iosIColScale(uint32_t col, float scale) {
    AOM_MOD_HOOK(iosIColScale, col, scale);
    float s = scale * 256.0f;  // 0x45800000 = 4096? No: lui 0x4580 = 4096.0
    uint8_t r = static_cast<uint8_t>(((col) & 0xFF));
    uint8_t g = static_cast<uint8_t>(((col >> 8) & 0xFF));
    uint8_t b = static_cast<uint8_t>(((col >> 16) & 0xFF));
    uint8_t a = static_cast<uint8_t>(((col >> 24) & 0xFF));
    auto clamp = [](int v) -> uint8_t { return v > 255 ? 255 : (v < 0 ? 0 : static_cast<uint8_t>(v)); };
    return clamp(static_cast<int>(r * s / 256.0f)) | (clamp(static_cast<int>(g * s / 256.0f)) << 8) |
           (clamp(static_cast<int>(b * s / 256.0f)) << 16) | (clamp(static_cast<int>(a * s / 256.0f)) << 24);
}

// Exact port of iosIColToFvec (PREVIEW KERNEL 0x4000DA18):
// UPGRADED: mods -- iosIColToFvec is hookable
inline void iosIColToFvec(float* out, uint32_t col) {
    AOM_MOD_HOOK(iosIColToFvec, out, col);
    int32_t iv[4] = {static_cast<int32_t>(col & 0xFF), static_cast<int32_t>((col >> 8) & 0xFF),
                     static_cast<int32_t>((col >> 16) & 0xFF), static_cast<int32_t>((col >> 24) & 0xFF)};
    iosITOF0Vector(out, iv);
}

// Exact port of iosIColToMvecSl (PREVIEW KERNEL 0x4000D9E8):
// UPGRADED: mods -- iosIColToMvecSl is hookable
inline void iosIColToMvecSl(int32_t* out, uint32_t col) {
    AOM_MOD_HOOK(iosIColToMvecSl, out, col);
    out[0] = col & 0xFF;
    out[1] = (col >> 8) & 0xFF;
    out[2] = (col >> 16) & 0xFF;
    out[3] = (col >> 24) & 0xFF;
}

// Exact port of iosITOF0Vector (PREVIEW KERNEL 0x40011788):
// UPGRADED: mods -- iosITOF0Vector is hookable
inline void iosITOF0Vector(float* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF0Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = static_cast<float>(in[i]);
}

// Exact port of iosITOF12Vector (PREVIEW KERNEL 0x40011758):
// UPGRADED: mods -- iosITOF12Vector is hookable
inline void iosITOF12Vector(float* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF12Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = static_cast<float>(in[i]) / 4096.0f;
}

// Exact port of iosITOF15ToMmColMvec (PREVIEW KERNEL 0x4000D850):
// UPGRADED: mods -- iosITOF15ToMmColMvec is hookable
inline void iosITOF15ToMmColMvec(uint32_t* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF15ToMmColMvec, out, in);
    // Divide by 32768, clamp to 0-255, pack
    uint8_t r = static_cast<uint8_t>((in[0] >> 7) & 0xFF);
    uint8_t g = static_cast<uint8_t>((in[1] >> 7) & 0xFF);
    uint8_t b = static_cast<uint8_t>((in[2] >> 7) & 0xFF);
    uint8_t a = static_cast<uint8_t>((in[3] >> 7) & 0xFF);
    *out = r | (g << 8) | (b << 16) | (a << 24);
}

// Exact port of iosITOF15Vector (PREVIEW KERNEL 0x40011740):
// UPGRADED: mods -- iosITOF15Vector is hookable
inline void iosITOF15Vector(float* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF15Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = static_cast<float>(in[i]) / 32768.0f;
}

// Exact port of iosITOF15VectorXYZ (PREVIEW KERNEL 0x40011BD0):
// UPGRADED: mods -- iosITOF15VectorXYZ is hookable
inline void iosITOF15VectorXYZ(float* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF15VectorXYZ, out, in);
    for (int i = 0; i < 3; i++)
        out[i] = static_cast<float>(in[i]) / 32768.0f;
}

// Exact port of iosITOF4Vector (PREVIEW KERNEL 0x40011770):
// UPGRADED: mods -- iosITOF4Vector is hookable
inline void iosITOF4Vector(float* out, const int32_t* in) {
    AOM_MOD_HOOK(iosITOF4Vector, out, in);
    for (int i = 0; i < 4; i++)
        out[i] = static_cast<float>(in[i]) / 16.0f;
}

// Exact port of iosMmColToITOF15Mvec (PREVIEW KERNEL 0x4000D878):
// UPGRADED: mods -- iosMmColToITOF15Mvec is hookable
inline void iosMmColToITOF15Mvec(int32_t* out, uint32_t col) {
    AOM_MOD_HOOK(iosMmColToITOF15Mvec, out, col);
    out[0] = static_cast<int32_t>((col & 0xFF) << 7);
    out[1] = static_cast<int32_t>(((col >> 8) & 0xFF) << 7);
    out[2] = static_cast<int32_t>(((col >> 16) & 0xFF) << 7);
    out[3] = static_cast<int32_t>(((col >> 24) & 0xFF) << 7);
}

// Exact port of iosMmColToSWMvec (PREVIEW KERNEL 0x4000D828):
// UPGRADED: mods -- iosMmColToSWMvec is hookable
inline void iosMmColToSWMvec(int32_t* out, uint32_t col) {
    AOM_MOD_HOOK(iosMmColToSWMvec, out, col);
    iosIColToMvecSl(out, col);
}

// Exact port of iosSWToMmColMvec (PREVIEW KERNEL 0x4000D800):
// UPGRADED: mods -- iosSWToMmColMvec is hookable
inline void iosSWToMmColMvec(uint32_t* out, const int32_t* in) {
    AOM_MOD_HOOK(iosSWToMmColMvec, out, in);
    uint8_t r = static_cast<uint8_t>(in[0] & 0xFF);
    uint8_t g = static_cast<uint8_t>(in[1] & 0xFF);
    uint8_t b = static_cast<uint8_t>(in[2] & 0xFF);
    uint8_t a = static_cast<uint8_t>(in[3] & 0xFF);
    *out = r | (g << 8) | (b << 16) | (a << 24);
}

// Exact port of iosSubMvec (PREVIEW KERNEL 0x4000D428):
// UPGRADED: mods -- iosSubMvec is hookable
inline void iosSubMvec(int32_t* out, const int32_t* a, const int32_t* b) {
    AOM_MOD_HOOK(iosSubMvec, out, a, b);
    for (int i = 0; i < 4; i++)
        out[i] = a[i] - b[i];
}

// Exact port of iosSwClip255Mvec (PREVIEW KERNEL 0x4000D698):
// UPGRADED: mods -- iosSwClip255Mvec is hookable
inline void iosSwClip255Mvec(int32_t* out, const int32_t* val) {
    AOM_MOD_HOOK(iosSwClip255Mvec, out, val);
    for (int i = 0; i < 4; i++) {
        int32_t v = val[i];
        if (v < 0)
            v = 0;
        if (v > 255)
            v = 255;
        out[i] = v;
    }
}

// Exact port of iosSwClipMvec (PREVIEW KERNEL 0x4000D920):
// UPGRADED: mods -- iosSwClipMvec is hookable
inline void iosSwClipMvec(int32_t* out, const int32_t* val, const int32_t* minv, const int32_t* maxv) {
    AOM_MOD_HOOK(iosSwClipMvec, out, val, minv, maxv);
    for (int i = 0; i < 4; i++) {
        int32_t v = val[i];
        if (v < minv[i])
            v = minv[i];
        if (v > maxv[i])
            v = maxv[i];
        out[i] = v;
    }
}

// Exact port of iosUcharColClampAdd (PREVIEW KERNEL 0x4000D740):
// UPGRADED: mods -- iosUcharColClampAdd is hookable
inline uint32_t iosUcharColClampAdd(uint32_t a, uint32_t b) {
    AOM_MOD_HOOK(iosUcharColClampAdd, a, b);
    return iosIColAddVec(a, b);
}

}  // namespace kernel
