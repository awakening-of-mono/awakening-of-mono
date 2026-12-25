#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "platform_backend.h"
#include "../camera/camera_context.h"  // struct CameraContext (iosglu*/gluUpdate*CameraContext)

// setLight (0x40215C90) — lighting/light_param.h.
namespace manager {
inline void setLight(uint8_t* colorMatrixOut, uint8_t* normalMatrixOut);
}

namespace manager {

// Exact port of printGifTag (PREVIEW MANAGER 0x40213880):
// UPGRADED: mods -- printGifTag is hookable
inline void printGifTag() {
    AOM_MOD_HOOK(printGifTag);
}

// Exact port of printPrimReg (PREVIEW MANAGER 0x40213888):
// UPGRADED: mods -- printPrimReg is hookable
inline void printPrimReg() {
    AOM_MOD_HOOK(printPrimReg);
}

// Exact port of gluGetBrightness (PREVIEW MANAGER 0x40213838):
// UPGRADED: mods -- gluGetBrightness is hookable
inline float gluGetBrightness(const float* rgb) {
    AOM_MOD_HOOK(gluGetBrightness, rgb);
    return rgb[0] * 0.299f + rgb[1] * 0.58699995f + rgb[2] * 0.11399999f;
}

// Exact port of glColor3f (PREVIEW MANAGER 0x40212808)
// UPGRADED: mods -- glColor3f is hookable
inline void glColor3f(float r, float g, float b) {
    AOM_MOD_HOOK(glColor3f, r, g, b);
    float* const c = glCurrentColor();  // GL state +0x90
    c[3] = 128.0f;
    c[0] = ::vu0::ps2_fmul(r, 255.0f);
    c[1] = ::vu0::ps2_fmul(g, 255.0f);
    c[2] = ::vu0::ps2_fmul(b, 255.0f);
    for (int i = 0; i < 4; ++i) {
        float f = c[i];
        if (255.0f < f) {
            c[i] = 255.0f;
            f = 255.0f;
        }
        if (f < 0.0f)
            c[i] = 0.0f;
    }
}

// Exact port of glReset (RETAIL MANAGER 0x40213100)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40212310 -- the reset packet is chained into layers 0..31
// UPGRADED: mods -- glReset is hookable
inline void glReset() {
    AOM_MOD_HOOK(glReset);
    ::manager::GlState* const s = glState();
    s->zOffset = 1.0f;
    ::manager::setLight(reinterpret_cast<uint8_t*>(s->lightColorMatrix),
                        reinterpret_cast<uint8_t*>(s->lightVectorMatrix));
    s->blend = 0;              // ABE
    s->perspectiveDivide = 1;  // perspective
    s->fixedTexCoord = 0;      // FST
    s->context2 = 0;           // CTXT
    s->zTest = 1;   // Z test
    s->zWrite = 1;  // Z write
    for (int32_t i = 0; i < 32; ++i) {
        ::kernel::iosDlPushLayer(i);
        ::kernel::iosDlChainTailCurrent(static_cast<std::int32_t>(cell::manager::glResetRegPacket));
        ::kernel::iosDlPopLayer();
    }
}

// get_cur_camera_context (0x402d9dc0) is defined in asset/sheet_fs.h after the
// TU-restructure; forward-declare it here (same pattern camera_context.h uses).
CameraContext* get_cur_camera_context();

// Exact port of iosgluGetCameraContext (PREVIEW MANAGER 0x40213570):
// UPGRADED: mods -- iosgluGetCameraContext is hookable
inline CameraContext* iosgluGetCameraContext() {
    AOM_MOD_HOOK(iosgluGetCameraContext);
    return get_cur_camera_context();
}

// Exact port of glSetFogFactor (RETAIL MANAGER 0x40214378)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40213588 -- view x clip x screen is at camera context +0x660
// UPGRADED: mods -- glSetFogFactor is hookable
inline float glSetFogFactor(const float* worldPos) {
    AOM_MOD_HOOK(glSetFogFactor, worldPos);
    using namespace vu0;

    const float fogFactor0 = getFogFactor0();  // 40063594
    const float fogFactor1 = getFogFactor1();  // 4006359c

    ::manager::GlState* const s = glState();
    const std::uint32_t stateWord = s->cameraContext.addr;  // 400635b0
    // The cell is 0 until gluUpdateCameraContext first runs; the PS2 then reads low RAM.
    const float* const viewMatrixData = ::kernel::ps2mem::ps2ptr<const ::manager::CameraContext>(stateWord)->matrix660;

    vec4f vf27 = load(viewMatrixData + 0);   // 400635b8 lqc2 vf27,0(v0)
    vec4f vf28 = load(viewMatrixData + 4);   // 400635bc
    vec4f vf29 = load(viewMatrixData + 8);   // 400635c0
    vec4f vf30 = load(viewMatrixData + 12);  // 400635c4

    vec4f vf23 = load(worldPos);  // 400635c8 lqc2 vf23,0(s0)

    // 400635a0 `swc1 f0,0(sp)` and 400635a4 `swc1 f0,12(sp)` write only .x and .w of the stack
    // quadword that 400635cc reloads as vf24; .y and .z are never stored and are never read.
    vec4f vf24 = {fogFactor0, 0.0f, 0.0f, fogFactor1};

    vec4f vf26 = qmtc2(255.0f);  // 400635d0/d4/d8/dc lui 0x437f -> qmtc2 t0,vf26

    vec4f acc = vmulabc_x(vf27, vf23);  // 400635e0
    acc = vmaddabc_y(acc, vf28, vf23);  // 400635e4
    acc = vmaddabc_z(acc, vf29, vf23);  // 400635e8
    vf23 = vmaddbc_w(acc, vf30, vf23);  // 400635ec

    vec4f vf25 = vmr32(vf24);              // 400635f0 vmr32.w vf25,vf24 -> vf25.w = vf24.x
    vf23 = vmax(vf23, VF00);               // 400635f4 vmax.w, only .w is read below
    const float Q = vdiv(VF00.w, vf23.w);  // 400635f8 vdiv Q,vf0w,vf23w  (+ 400635fc vwaitq)

    vec4f vf31 = VF00;
    const float accW = vf24.w * VF00.w;            // 40063600 vmula.w ACC,vf24,vf0
    vf31.w = accW + vf25.w * Q;                    // 40063604 vmaddq.w vf31,vf25,Q
    vf31.x = VF00.x + vf31.w;                      // 40063608 vaddbc.x.w vf31,vf0,vf31
    vf31.x = (vf31.x < vf26.x) ? vf31.x : vf26.x;  // 4006360c vmini.x vf31,vf31,vf26
    vf31.x = (vf31.x > VF00.x) ? vf31.x : VF00.x;  // 40063610 vmax.x vf31,vf31,vf0

    const float fValue = vf31.x;  // 40063614/18 qmfc2 t0,vf31 -> mtc1 f2,t0

    // 4006361c-40063648: the R5900 float-to-int sequence with the 2^31 bias correction.
    int iValue;
    if (fValue >= 2147483648.0f) {  // 4006362c c.ole.s f1,f2 / 40063630 bc1f
        iValue = static_cast<int>(fValue - 2147483648.0f) | 0x80000000;
    } else {
        iValue = static_cast<int>(fValue);  // 40063624 cvt.w.s f3,f2 / 40063628 mfc1 a0,f3
    }

    s->fogFactor = static_cast<std::uint32_t>(iValue);  // 40063654 sw a0,96(v1)
    return fValue;                                      // 40063634 mov.s f0,f2 (delay slot)
}

// Exact port of glNormal4f (PREVIEW MANAGER 0x402126F8): glNormal4fv of (x, y, z, w).
// UPGRADED: mods -- glNormal4f is hookable
inline void glNormal4f(float x, float y, float z, float w) {
    AOM_MOD_HOOK(glNormal4f, x, y, z, w);
    alignas(16) const float n[4] = {x, y, z, w};
    ::glNormal4fv(n);
}

// Exact port of glTexCoord2f (PREVIEW MANAGER 0x40212A20)
// UPGRADED: mods -- glTexCoord2f is hookable
inline void glTexCoord2f(float u, float v) {
    AOM_MOD_HOOK(glTexCoord2f, u, v);
    float* const st = &glCurrentTexCoord();  // GL state +0xA0
    st[0] = u;
    st[1] = v;
    st[2] = 1.0f;
    *reinterpret_cast<int32_t*>(st + 3) = 0;
}

// Exact port of glVertex2f (RETAIL MANAGER 0x40213868)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40212A78 -- z is retail .rodata 0x40325134
// UPGRADED: mods -- glVertex2f is hookable
// A screen-space vertex, z = the .rodata FLT_MAX, w = 1.
inline void glVertex2f(float x, float y) {
    AOM_MOD_HOOK(glVertex2f, x, y);
    ::glVertexColorPrep(0);
    ::manager::GlState* const s = glState();
    const float z = glVertex2fDepth();
    float* const p = s->vertices[static_cast<uint32_t>(s->vertexCount)].pos;
    p[0] = x;
    p[1] = y;
    p[2] = z;
    p[3] = 1.0f;
    glEmitVertex(s->vertexCount);
}

}  // namespace manager
