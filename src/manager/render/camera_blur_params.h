#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

void gluGetLookAtPosition(float* out, float distance);

// Exact port of cameraBlurClearIntensityArray (PREVIEW MANAGER 0x4020FA20)
// UPGRADED: mods -- cameraBlurClearIntensityArray is hookable
inline void cameraBlurClearIntensityArray() {
    AOM_MOD_HOOK(cameraBlurClearIntensityArray);
    float* const intensity = &cameraBlurIntensity();
    float* const savedLookAt = cameraBlurSavedLookAt();
    const float* const blurDist = &blurDistArray();

    // 4020fa24..50: v0 = cells+0x1c, then eight `sw zero` walking down by 4.
    for (int32_t i = 7; i >= 0; --i) {
        intensity[i] = 0.0f;
    }
    float lookAt[4];                          // sp+0
    gluGetLookAtPosition(lookAt, *blurDist);  // 4020fa58 a0=sp / 4020fa5c jal / 4020fa60 f12
    std::memcpy(savedLookAt, lookAt, 16);     // 4020fa68 lq v1,0(sp) / 4020fa74 sq v1,0(v0)
}

// Exact port of skipBlur (RETAIL MANAGER 0x402107A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020F9C8 -- the cell is 0x403198D0, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- skipBlur is hookable
inline void skipBlur(int value) {
    AOM_MOD_HOOK(skipBlur, value);
    ::blurSkipCount() = value;
}

// Exact port of getCameraBlurSw (RETAIL MANAGER 0x40210870)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FA80 -- the cell is 0x403198F4, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getCameraBlurSw is hookable
inline int* getCameraBlurSw() {
    AOM_MOD_HOOK(getCameraBlurSw);
    return &cameraBlurSw();
}

// Exact port of getBlurAlsoChara (RETAIL MANAGER 0x40210880)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FA90 -- the cell is 0x403198F8, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurAlsoChara is hookable
inline int* getBlurAlsoChara() {
    AOM_MOD_HOOK(getBlurAlsoChara);
    return &::blurAlsoChara();
}

// Exact port of getBlurWorkSize (RETAIL MANAGER 0x40210890)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAA0 -- the cell is 0x403198FC, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurWorkSize is hookable
inline int* getBlurWorkSize() {
    AOM_MOD_HOOK(getBlurWorkSize);
    return &::blurWorkSize();
}

// Exact port of getNBlurPlanes (RETAIL MANAGER 0x402108A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAB0 -- the cell is 0x40319900, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getNBlurPlanes is hookable
inline int* getNBlurPlanes() {
    AOM_MOD_HOOK(getNBlurPlanes);
    return &nBlurPlanes();
}

// Exact port of getBlurIntensity (RETAIL MANAGER 0x402108B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAC0 -- the cell is 0x40319904, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurIntensity is hookable
inline float* getBlurIntensity() {
    AOM_MOD_HOOK(getBlurIntensity);
    return reinterpret_cast<float*>(&::blurIntensity());
}

// Exact port of getBlurZBase (RETAIL MANAGER 0x402108C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAD0 -- the cell is 0x4031990C, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurZBase is hookable
inline float* getBlurZBase() {
    AOM_MOD_HOOK(getBlurZBase);
    return &::blurZBase();
}

// Exact port of getBlurMinThreshold (RETAIL MANAGER 0x402108D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAE0 -- the cell is 0x40319910, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurMinThreshold is hookable
inline float* getBlurMinThreshold() {
    AOM_MOD_HOOK(getBlurMinThreshold);
    return &blurMinThreshold();
}

// Exact port of getBlurMaxThreshold (RETAIL MANAGER 0x402108E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FAF0 -- the cell is 0x40319914, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurMaxThreshold is hookable
inline float* getBlurMaxThreshold() {
    AOM_MOD_HOOK(getBlurMaxThreshold);
    return &blurMaxThreshold();
}

// Exact port of getBlurShutterSpeed (RETAIL MANAGER 0x402108F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FB00 -- the cell is 0x40319918, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurShutterSpeed is hookable
inline float* getBlurShutterSpeed() {
    AOM_MOD_HOOK(getBlurShutterSpeed);
    return &blurShutterSpeed();
}

// Exact port of getBlurXYZRatio (RETAIL MANAGER 0x40210900)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FB10 -- the cell is 0x4031991C, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurXYZRatio is hookable
inline float* getBlurXYZRatio() {
    AOM_MOD_HOOK(getBlurXYZRatio);
    return &::blurXYZRatio();
}

// Exact port of getBlurCamMoveThreshold (RETAIL MANAGER 0x40210910)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FB20 -- the cell is 0x40319920, not the preview RENDER_STATE_BASE offset
// UPGRADED: mods -- getBlurCamMoveThreshold is hookable
inline float* getBlurCamMoveThreshold() {
    AOM_MOD_HOOK(getBlurCamMoveThreshold);
    return &blurCamMoveThreshold();
}

// Exact port of setFadeColor (PREVIEW MANAGER 0x4020F9D8): absolute write to the 1:1-mapped fade-color
// UPGRADED: mods -- setFadeColor is hookable
inline void setFadeColor(int32_t mode) {
    AOM_MOD_HOOK(setFadeColor, mode);
    int32_t* fadeColor = &::fadeColor();
    if (mode == 0) {
        fadeColor[0] = 0;
        fadeColor[1] = 0;
        fadeColor[2] = 0;
    } else if (mode == 1) {
        fadeColor[0] = 200;
        fadeColor[1] = 200;
        fadeColor[2] = 200;
    }
}

// Exact port of GetBlurRadius (RETAIL MANAGER 0x4020FF50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020E910 -- the y cell is retail .rodata 0x40324FC0
// UPGRADED: mods -- GetBlurRadius is hookable
// UNRECOVERABLE: PS2 EABI takes GPR and FP arguments from independent pools, so the position of
// camCtx relative to pz/px is not decidable from this code, and the two call sites cannot decide
// it either.  What IS fixed: a0 is the only GPR argument and f12 precedes f13.  CHOICE: pointer
// first, then f12, then f13.  TIE-BREAKER: no host call site existed when this was written, so
// it keeps the pointer-first shape the previous declaration already had.
inline float GetBlurRadius(uint8_t* camCtx, float pz, float px) {
    AOM_MOD_HOOK(GetBlurRadius, camCtx, pz, px);
    using namespace vu0;

    // 4020ff50/5c -- absolute MANAGER data cell, NOT an offset from camCtx.
    const float py = blurRadiusZeroVec();

    // sp+32..47 = { f13, cell, f12, 1.0f }; lqc2 vf8,0(sp+32).
    vec4f vf8;
    vf8.x = px;    // f13
    vf8.y = py;    // 0x40324FC0
    vf8.z = pz;    // f12
    vf8.w = 1.0f;  // 3f800000

    vec4f vf14 = load(camCtx + 0xC0);
    vec4f vf15 = load(camCtx + 0xD0);
    vec4f vf16 = load(camCtx + 0xE0);
    vec4f vf17 = load(camCtx + 0xF0);

    vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);

    // f0 = vf10.x (sp+16), f1 = vf10.w (sp+28); div.s then sub.s.
    return ::vu0::ps2_div(vf10.x, vf10.w) - 2048.0f;
}

// Exact port of glBlendFunc (PREVIEW MANAGER 0x402111A8): one ALPHA_1 (ALPHA_2 under CTXT) entry
// in the open packet, (A - B) * C + Cd with FIX 0x80. (5,6) blend, (5,1) add, (6,1) subtract,
// (7,1) Cs * Ad + Cd, (8,1) (Cs - Cd) * Ad + Cd; any other pair writes nothing.
// UPGRADED: mods -- glBlendFunc is hookable
inline void glBlendFunc(int32_t srcFactor, int64_t dstFactor) {
    AOM_MOD_HOOK(glBlendFunc, srcFactor, dstFactor);
    uint64_t a, b, c;
    if (srcFactor == 5 && dstFactor == 6) {
        a = 0, b = 1, c = 0;
    } else if (srcFactor == 5 && dstFactor == 1) {
        a = 0, b = 2, c = 0;
    } else if (srcFactor == 6 && dstFactor == 1) {
        a = 2, b = 0, c = 0;
    } else if (srcFactor == 7 && dstFactor == 1) {
        a = 0, b = 2, c = 1;
    } else if (srcFactor == 8 && dstFactor == 1) {
        a = 0, b = 1, c = 1;
    } else {
        return;
    }
    const uint32_t reg = (glAlphaContext2() != 0) ? 0x43u : 0x42u;
    uint32_t* const cursor = &glRegPacketCursor();
    const uint32_t p = *cursor;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p) = a | 0x8000000000ull | (c << 4) | (b << 2) | 0x40;
    *cursor = p + 8;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p + 8) = reg;
    *cursor = p + 16;
}

}  // namespace manager
