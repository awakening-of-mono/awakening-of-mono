#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetSinCosf (0x40010DD8) — glRotatex/y/z
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "gl_state_struct.h"
#include "graph_env_struct.h"
#include "render_disp_list_packet.h"  // manager::renderDispListPacket (0x402114D0)

inline void glEnd();                 // 0x402110B8, below
inline void glVertexColorPrep(int);  // 0x402113B0, below
namespace manager {
inline void glEmitVertex(int32_t idx);  // 0x40211788, below
inline void glFlushPrimitive();         // 0x40210DD8, manager/render/gl_flush_primitive.h
}

namespace manager {

namespace CameraContextOffsets {
constexpr int CONTEXT_ARRAY = 0x16060;    // array of camera context pointers
constexpr int CONTEXT_INDEX = 0x9f24;     // current context index
constexpr int INITIAL_CONTEXT = 0x160e0;  // first camera context address
constexpr int VIEW_PARAM = 0x0c;          // view parameter (from texReset)
constexpr int POSITION = 0x140;           // camera position (Vec4)
constexpr int FORWARD = 0x150;            // camera forward direction (Vec4)
}

// --- ADPCM Audio (from adpcm* decompilation) ---
namespace ADPCM {
constexpr int MAX_CHANNELS = 3;        // max 3 channels
constexpr int CHANNEL_STRIDE = 0x530;  // 1328 bytes per channel
constexpr int CHANNEL_BASE = 0x7728;   // channel data base address
constexpr int PAN_OFFSET = 0x750c;     // pan value within channel data
constexpr int PITCH_OFFSET = 0x7508;   // pitch value within channel data
constexpr int INIT_FLAG = 0x9be8;      // ADPCM system initialized
}

// --- Display sorting (from initSortDisplayObj) ---
namespace DisplaySort {
constexpr float MAX_DRAW_DISTANCE = 200.0f;  // 0x43480000
constexpr int PRIORITY_LEVELS = 10;          // sort priority count
}

// Exact port of glSetReg (PREVIEW MANAGER 0x40213418): one A+D entry, value then register, at the
// packet cursor (GL state +0x04).
// UPGRADED: mods -- glSetReg is hookable
inline void glSetReg(uint64_t gsRegAddr, uint64_t value) {
    AOM_MOD_HOOK(glSetReg, gsRegAddr, value);
    uint32_t* const cursor = &glRegPacketCursor();
    const uint32_t p = *cursor;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p) = value;
    *cursor = p + 8;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p + 8) = gsRegAddr;
    *cursor = p + 16;
}

// Exact port of glSetFogFactorDirect (PREVIEW MANAGER 0x40213660)
// UPGRADED: mods -- glSetFogFactorDirect is hookable
inline void glSetFogFactorDirect(int32_t fogValue) {
    AOM_MOD_HOOK(glSetFogFactorDirect, fogValue);
    reinterpret_cast<int32_t&>(glFogFactor()) = fogValue;  // 40063668
}

// Exact port of glSetLightColor (PREVIEW MANAGER 0x402134D0)
// UPGRADED: mods -- glSetLightColor is hookable
inline void glSetLightColor(const void* colorBlock) {
    AOM_MOD_HOOK(glSetLightColor, colorBlock);
    ::kernel::iosCopyMatrix(*glLightColorMatrix(),
                            *reinterpret_cast<const ::kernel::Mat4*>(colorBlock));  // 400634E8
}

// Exact port of glSetLightVector (PREVIEW MANAGER 0x402134B0)
// UPGRADED: mods -- glSetLightVector is hookable
inline void glSetLightVector(const void* vectorBlock) {
    AOM_MOD_HOOK(glSetLightVector, vectorBlock);
    ::kernel::iosCopyMatrix(*glLightVectorMatrix(),
                            *reinterpret_cast<const ::kernel::Mat4*>(vectorBlock));  // 400634C8
}

// Exact port of graphSetFogParam (PREVIEW MANAGER 0x40213B70)
// UPGRADED: mods -- graphSetFogParam is hookable
// UNRECOVERABLE: the PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools,
// so the source order of the four ints and the two floats is not decidable from the code.
// CHOICE (tie-breaker: the order the single call site setFogImmediate builds them in --
// colours first, then the offset, then the two fog scalars): (r, g, b, fogOffset, fA, fB).
inline void graphSetFogParam(int32_t r, int32_t g, int32_t b, int32_t fogOffset, float fogA, float fogB) {
    AOM_MOD_HOOK(graphSetFogParam, r, g, b, fogOffset, fogA, fogB);
    ::manager::Genv* const st = ::manager::genv();
    st->fogOffset = fogOffset;                                // 40063b98
    st->fogParamA = fogA;                                     // 40063b9c
    st->fogParamB = fogB;                                     // 40063ba0
    st->fogColorR = r;                                        // 40063ba4
    st->fogColorG = g;                                        // 40063ba8
    st->fogColorB = b;                                        // 40063bac
    const int32_t workBufId = ::kernel::iosDlGetWorkBufId();  // 40063bb4
    const uint64_t packed = static_cast<uint64_t>(static_cast<uint32_t>(r)) |
                            (static_cast<uint64_t>(static_cast<uint32_t>(g)) << 8) |
                            (static_cast<uint64_t>(static_cast<uint32_t>(b)) << 16);
    *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(cell::manager::graphLayerFogColorReg) + static_cast<uintptr_t>(0xb0 * workBufId))) =
        packed;  // 40063bec
}

// Exact port of setFogImmediate (RETAIL MANAGER 0x4020E538)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020DB20 -- calls iosSetClearColor (retail's iosSetBGColor slot)
// UPGRADED: mods -- setFogImmediate is hookable
inline void setFogImmediate() {
    AOM_MOD_HOOK(setFogImmediate);
    ::manager::FogCellParams* const cur = fogCurrentParams();  // a3
    const void* const req = fogTargetParams();
    std::memcpy(cur, req, 40);

    const float mul = fogColorMulRatio();
    const int32_t fogRed = static_cast<int32_t>(static_cast<float>(cur->colorR) * mul);    // R
    const int32_t fogGreen = static_cast<int32_t>(static_cast<float>(cur->colorG) * mul);  // G
    const int32_t fogBlue = static_cast<int32_t>(static_cast<float>(cur->colorB) * mul);   // B

    const int32_t fogOffset = cur->offset;
    if (cur->mode != 0) {
        graphSetFogParam(fogRed, fogGreen, fogBlue, fogOffset, 0.0f, 510.0f);
    } else {
        const float nearDist = cur->nearDist;  // f1
        const float farDist = cur->farDist;    // f12
        const float nearRate = cur->nearRate;  // f2
        const float farRate = cur->farRate;    // f0
        const float rate = cur->rate;          // f6
        const float sum = farDist + nearDist;
        const float diff = farDist - nearDist;
        float fogParamB = (farRate - nearRate) * sum;                   // dc34/dc48
        float fogParamA = (farDist * nearDist) * (nearRate - farRate);  // dc40/dc3c/dc4c
        fogParamB = ::vu0::ps2_div(fogParamB, diff);
        fogParamA = ::vu0::ps2_div(fogParamA, diff);
        fogParamB = fogParamB + (farRate + nearRate);  // dc44/dc68
        fogParamB = fogParamB * rate;
        graphSetFogParam(fogRed, fogGreen, fogBlue, fogOffset, fogParamA, fogParamB);
    }

    int32_t br = fogRed, bg = fogGreen, bb = fogBlue;
    if (::bgColorLock() != 0) {
        br = static_cast<int32_t>(::bgColorR());  // .bss+0x118
        bg = static_cast<int32_t>(::bgColorG());  // .bss+0x11c
        bb = static_cast<int32_t>(::bgColorB());  // .bss+0x120
    }
    ::kernel::iosSetClearColor(br, bg, bb);

    fogColorMulRatio() = 1.0f;
}

// Defined in src/link/link_globals.cpp (namespace manager), with the reloc/NOBITS
// derivation and the baked image words recorded there.
extern std::uint32_t gFogParamDefaultRom[10];  // MANAGER .data 0x40309EF8
extern std::uint32_t gFogParamBlock[20];       // MANAGER .bss  0x4031B2C8 .. +0x50

// Exact port of setFogParamDefault (PREVIEW MANAGER 0x4020DED0), 48 instructions.
// UPGRADED: mods -- setFogParamDefault is hookable
inline void setFogParamDefault() {
    AOM_MOD_HOOK(setFogParamDefault);
    void* const cur = fogCurrentParams();       // .bss+0xF0
    void* const req = fogTargetParams();        // .bss+0xC8
    std::memcpy(cur, gFogParamDefaultRom, 40);  // ROM   -> .bss+0xF0
    std::memcpy(req, cur, 40);                  // +0xF0 -> .bss+0xC8
}

// The GL state block is MANAGER sect-6 0x40309F80 ("s" below): +0x00 camera context, +0x04 packet
// cursor, +0x08 packet start, +0x0C GL primitive type, +0x10 GS primitive, +0x14..+0x30 the PRIM
// bits, +0x34/+0x38 Z test/write, +0x5C perspective divide, +0x60 fog byte, +0x80 normal, +0x90
// colour, +0xA0 st, +0x130/+0x170 light matrices, +0x1B0 mode word, +0x1B4 no-kick run, +0x1F0
// 256 vertices of 64 bytes (clip coords, position, st, colour), +0x41F0 vertex count, +0x41F4 Z
// scale, +0x41F8 per-vertex clip flags, +0x4300/+0x4A90 the two clip buffers, +0x5220 no packet.

// Exact port of glBeginWithDlLayerNo (RETAIL MANAGER 0x40210980)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FB90 -- the primitive tables are retail .rodata 0x40324FF0 / 0x40324FD0
// UPGRADED: mods -- glBeginWithDlLayerNo is hookable
// Opens a PATH1 packet (DMA tag, GIF tag with A+D, TEST, PRIM) at the DL cursor. Returns 1 for a bad
// type, -1 if a packet is open.
inline int32_t glBeginWithDlLayerNo(int32_t primType, int32_t layer) {
    AOM_MOD_HOOK(glBeginWithDlLayerNo, primType, layer);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::GlState* const s = glState();
    s->primType = primType;
    s->vertexCount = 0;
    ::kernel::iosDlPushLayer(layer);
    if (static_cast<uint32_t>(primType) >= 9)
        return 1;
    int32_t aa = 0;  // jump table 0x40325010: the AA1 bit of lines (cap 7) or polygons (cap 8)
    if (primType == 1 || primType == 2)
        aa = s->lineSmooth;
    else if (primType >= 3 && primType <= 7)
        aa = s->polygonSmooth;
    if (reinterpret_cast<int32_t&>(s->packetCursor) != 0)
        return -1;
    s->noPacket = 0;
    const int32_t pkt = ::kernel::iosGetPacketPtrPath1();
    reinterpret_cast<int32_t&>(s->packetCursor) = pkt;
    reinterpret_cast<int32_t&>(s->packetStart) = pkt;
    if (pkt == 0) {
        s->noPacket = 1;
        return 0;
    }
    uint64_t* const gifLo = ps2ptr<uint64_t>(static_cast<uint32_t>(pkt) + 16);
    uint64_t* const gifHi = ps2ptr<uint64_t>(static_cast<uint32_t>(pkt) + 24);
    *gifLo = 0;
    *gifHi = 0;
    *gifLo |= ::kernel::gsp1::GIFTAG_EOP;  // EOP
    *gifLo = (*gifLo & ~(::kernel::gsp1::GIFTAG_NREG_MASK << ::kernel::gsp1::GIFTAG_NREG_SHIFT)) |
             (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT);                                // NREG 1
    *gifHi = (*gifHi & ~::kernel::gsp1::GIFTAG_REGS_DESC_MASK) | ::kernel::gsp1::PK_AD;  // REGS0 A+D
    reinterpret_cast<int32_t&>(s->packetCursor) += 32;
    if (primType == 8)
        return 0;  // a packet for glSetReg entries only
    const int32_t gsPrim = glPrimTypeToGsPrim()[primType];
    s->gouraud = 1;
    s->gsPrim = gsPrim;
    s->unused_1B8 = 0;
    s->noKickCount = glPrimVertexCount()[gsPrim] - 1;
    *reinterpret_cast<uint64_t*>(&s->modeFlags) &= ~::manager::kGlModeFanCentreOutside;

    // TEST_1/TEST_2: ZTE, ZTST = Z test + 1. Without Z write the alpha test fails every pixel with
    // AFAIL FB_ONLY, so colour is written and Z is not.
    const uint64_t test = (s->zWrite != 0) ? 0x1164Aull : 0x11001ull;
    uint32_t p = s->packetCursor;
    *ps2ptr<uint64_t>(p) = static_cast<uint64_t>(static_cast<int64_t>(s->zTest + 1) * 131072) | test;
    s->packetCursor = p + 16;
    *ps2ptr<uint64_t>(p + 8) = (s->context2 == 0) ? 0x47u : 0x48u;

    const uint64_t prim = static_cast<uint64_t>(static_cast<int64_t>(s->gsPrim)) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->gouraud)) << 3) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->texture)) << 4) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->fog)) << 5) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->blend)) << 6) |
                          (static_cast<uint64_t>(static_cast<int64_t>(aa)) << 7) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->fixedTexCoord)) << 8) |
                          (static_cast<uint64_t>(static_cast<int64_t>(s->context2)) << 9);
    p = s->packetCursor;
    *ps2ptr<uint64_t>(p) = prim;
    s->packetCursor = p + 8;
    *ps2ptr<uint64_t>(p + 8) = 0;  // PRIM
    s->packetCursor = p + 16;
    return 0;
}

// Exact port of glBegin (PREVIEW MANAGER 0x40212588): glBeginWithDlLayerNo on the current layer.
// UPGRADED: mods -- glBegin is hookable
inline int32_t glBegin(int32_t primType) {
    AOM_MOD_HOOK(glBegin, primType);
    return glBeginWithDlLayerNo(primType, ::kernel::iosDlGetLayer());
}

// Exact port of gluSetWrapMode (PREVIEW MANAGER 0x402134F0): a type-8 packet holding CLAMP_1, WMS
// clamped when s == 0 and WMT when t == 0.
// UPGRADED: mods -- gluSetWrapMode is hookable
inline void gluSetWrapMode(int s, int t) {
    AOM_MOD_HOOK(gluSetWrapMode, s, t);
    glBeginWithDlLayerNo(8, ::kernel::iosDlGetLayer());
    uint64_t clamp = (s == 0) ? 1u : 0u;
    if (t == 0)
        clamp |= 4;
    uint32_t* const cursor = &glRegPacketCursor();
    const uint32_t p = *cursor;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p) = clamp;
    *cursor = p + 8;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p + 8) = 8;  // CLAMP_1
    *cursor = p + 16;
    ::glEnd();
}

}  // namespace manager

// The GL matrix stack: MANAGER sect-13 +0x160 = 0x4031B360, 64-byte entries; the index at +0x960.
// Exact port of glLoadMatrixf (PREVIEW MANAGER 0x40212DD0)
// UPGRADED: mods -- glLoadMatrixf is hookable
inline void glLoadMatrixf(const float* matrix) {
    AOM_MOD_HOOK(glLoadMatrixf, matrix);
    const uint32_t i = glMatrixStackIndex();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(&glMatrixStack()[i]),
                            *reinterpret_cast<const ::kernel::Mat4*>(matrix));
}

// Exact port of glLoadIdentity (PREVIEW MANAGER 0x40212DA8): the stack is reset to entry 0.
// UPGRADED: mods -- glLoadIdentity is hookable
inline void glLoadIdentity() {
    AOM_MOD_HOOK(glLoadIdentity);
    reinterpret_cast<int32_t&>(glMatrixStackIndex()) = 0;
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(glMatrixStack()));
}

// Exact port of glPushMatrix (PREVIEW MANAGER 0x40212E30)
// UPGRADED: mods -- glPushMatrix is hookable
inline void glPushMatrix() {
    AOM_MOD_HOOK(glPushMatrix);
    int32_t* const idx = reinterpret_cast<int32_t*>(&glMatrixStackIndex());
    const int32_t i = *idx + 1;
    *idx = i;
    if (i >= 32) {
        *idx = 32;
        return;
    }
    ::manager::GlMatrixEntry* const top = &glMatrixStack()[i];
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(top), *reinterpret_cast<const ::kernel::Mat4*>(top - 1));
}

// Exact port of glPopMatrix (PREVIEW MANAGER 0x40212E90)
// UPGRADED: mods -- glPopMatrix is hookable
inline void glPopMatrix() {
    AOM_MOD_HOOK(glPopMatrix);
    int32_t* const idx = reinterpret_cast<int32_t*>(&glMatrixStackIndex());
    const int32_t i = *idx - 1;
    *idx = (i < 0) ? 0 : i;
}

// Exact port of glTranslatef (PREVIEW MANAGER 0x40212EB0): row 3 = M * (x, y, z, 1).
// UPGRADED: mods -- glTranslatef is hookable
inline void glTranslatef(float x, float y, float z) {
    AOM_MOD_HOOK(glTranslatef, x, y, z);
    using namespace ::vu0;
    uint8_t* const m = reinterpret_cast<uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const vec4f v = {x, y, z, 1.0f};
    vec4f acc = vmulabc_x(load(m), v);
    acc = vmaddabc_y(acc, load(m + 0x10), v);
    acc = vmaddabc_z(acc, load(m + 0x20), v);
    store(m + 0x30, vmaddbc_w(acc, load(m + 0x30), v));
}

// Exact port of glScalef (PREVIEW MANAGER 0x40212F20): M = diag(x, y, z, 1) * M.
// UPGRADED: mods -- glScalef is hookable
inline void glScalef(float x, float y, float z) {
    AOM_MOD_HOOK(glScalef, x, y, z);
    using namespace ::vu0;
    alignas(16) float d[16] = {};
    d[0] = x;
    d[5] = y;
    d[10] = z;
    d[15] = 1.0f;
    uint8_t* const m = reinterpret_cast<uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const vec4f r0 = load(m), r1 = load(m + 0x10), r2 = load(m + 0x20), r3 = load(m + 0x30);
    vec4f out[4];
    for (int k = 0; k < 4; ++k) {
        const vec4f e = load(d + k * 4);
        vec4f acc = vmulabc_x(r0, e);
        acc = vmaddabc_y(acc, r1, e);
        acc = vmaddabc_z(acc, r2, e);
        out[k] = vmaddbc_w(acc, r3, e);
    }
    for (int k = 0; k < 4; ++k)
        store(m + k * 16, out[k]);
}

// Exact port of glRotatex (PREVIEW MANAGER 0x40213008): M = Rx * M, sincos from iosGetSinCosf.
// UPGRADED: mods -- glRotatex is hookable
inline void glRotatex(float angle) {
    AOM_MOD_HOOK(glRotatex, angle);
    using namespace ::vu0;
    alignas(16) float sc[4];
    ::kernel::iosGetSinCosf(sc, angle);
    alignas(16) float r[16] = {};
    r[0] = 1.0f;
    r[5] = sc[0];
    r[6] = sc[1];
    r[9] = -sc[1];
    r[10] = sc[0];
    r[15] = 1.0f;
    uint8_t* const m = reinterpret_cast<uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const vec4f r0 = load(m), r1 = load(m + 0x10), r2 = load(m + 0x20), r3 = load(m + 0x30);
    vec4f out[4];
    for (int k = 0; k < 4; ++k) {
        const vec4f e = load(r + k * 4);
        vec4f acc = vmulabc_x(r0, e);
        acc = vmaddabc_y(acc, r1, e);
        acc = vmaddabc_z(acc, r2, e);
        out[k] = vmaddbc_w(acc, r3, e);
    }
    for (int k = 0; k < 4; ++k)
        store(m + k * 16, out[k]);
}

// Exact port of glRotatey (PREVIEW MANAGER 0x40213158)
// UPGRADED: mods -- glRotatey is hookable
inline void glRotatey(float angle) {
    AOM_MOD_HOOK(glRotatey, angle);
    using namespace ::vu0;
    alignas(16) float sc[4];
    ::kernel::iosGetSinCosf(sc, angle);
    alignas(16) float r[16] = {};
    r[0] = sc[0];
    r[2] = -sc[1];
    r[5] = 1.0f;
    r[8] = sc[1];
    r[10] = sc[0];
    r[15] = 1.0f;
    uint8_t* const m = reinterpret_cast<uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const vec4f r0 = load(m), r1 = load(m + 0x10), r2 = load(m + 0x20), r3 = load(m + 0x30);
    vec4f out[4];
    for (int k = 0; k < 4; ++k) {
        const vec4f e = load(r + k * 4);
        vec4f acc = vmulabc_x(r0, e);
        acc = vmaddabc_y(acc, r1, e);
        acc = vmaddabc_z(acc, r2, e);
        out[k] = vmaddbc_w(acc, r3, e);
    }
    for (int k = 0; k < 4; ++k)
        store(m + k * 16, out[k]);
}

// Exact port of glRotatez (PREVIEW MANAGER 0x402132B0)
// UPGRADED: mods -- glRotatez is hookable
inline void glRotatez(float angle) {
    AOM_MOD_HOOK(glRotatez, angle);
    using namespace ::vu0;
    alignas(16) float sc[4];
    ::kernel::iosGetSinCosf(sc, angle);
    alignas(16) float r[16] = {};
    r[0] = sc[0];
    r[1] = sc[1];
    r[4] = -sc[1];
    r[5] = sc[0];
    r[10] = 1.0f;
    r[15] = 1.0f;
    uint8_t* const m = reinterpret_cast<uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const vec4f r0 = load(m), r1 = load(m + 0x10), r2 = load(m + 0x20), r3 = load(m + 0x30);
    vec4f out[4];
    for (int k = 0; k < 4; ++k) {
        const vec4f e = load(r + k * 4);
        vec4f acc = vmulabc_x(r0, e);
        acc = vmaddabc_y(acc, r1, e);
        acc = vmaddabc_z(acc, r2, e);
        out[k] = vmaddbc_w(acc, r3, e);
    }
    for (int k = 0; k < 4; ++k)
        store(m + k * 16, out[k]);
}

// Exact port of glRotatef (PREVIEW MANAGER 0x40211EE0): z, then y, then x, each by
// (scale * angle) * pi / 360 -- the binary inlines the rotations glRotatez/y/x perform.
// UPGRADED: mods -- glRotatef is hookable
// UNRECOVERABLE: whether the int precedes the floats. a0 and f12..f14 are separate EABI pools, so
// (int, float, float, float) and (float, float, float, int) compile alike. CHOICE: int first.
// TIE-BREAKER: no caller in either module decides it.
inline void glRotatef(int32_t scale, float x, float y, float z) {
    AOM_MOD_HOOK(glRotatef, scale, x, y, z);
    using ::vu0::ps2_div;
    using ::vu0::ps2_fmul;
    const float k = static_cast<float>(scale);
    glRotatez(ps2_div(ps2_fmul(ps2_fmul(k, z), 3.1415925f), 360.0f));
    glRotatey(ps2_div(ps2_fmul(ps2_fmul(k, y), 3.1415925f), 360.0f));
    glRotatex(ps2_div(ps2_fmul(ps2_fmul(k, x), 3.1415925f), 360.0f));
}

// Exact port of glGetMatrixf (PREVIEW MANAGER 0x40212E00)
// UPGRADED: mods -- glGetMatrixf is hookable
inline void glGetMatrixf(float* out) {
    AOM_MOD_HOOK(glGetMatrixf, out);
    const uint32_t i = glMatrixStackIndex();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(out),
                            *reinterpret_cast<const ::kernel::Mat4*>(&glMatrixStack()[i]));
}

// Exact port of glGetCurrentMatrix (PREVIEW MANAGER 0x40213448): the same copy as glGetMatrixf.
// UPGRADED: mods -- glGetCurrentMatrix is hookable
inline void glGetCurrentMatrix(float* out) {
    AOM_MOD_HOOK(glGetCurrentMatrix, out);
    const uint32_t i = glMatrixStackIndex();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(out),
                            *reinterpret_cast<const ::kernel::Mat4*>(&glMatrixStack()[i]));
}

// Exact port of glMatrixMode (PREVIEW MANAGER 0x40212580)
// UPGRADED: mods -- glMatrixMode is hookable
inline void glMatrixMode(int mode) {
    AOM_MOD_HOOK(glMatrixMode, mode);
    // No-op: PS2 uses single matrix mode
}

// glVertex*: glVertexColorPrep (0 = screen space, 1 = projected), the position into vertex
// +0x41F0 of the buffer at GL state +0x1F0 (+0x10 within the 64-byte entry), then glEmitVertex.

// Exact port of glVertex2fv (RETAIL MANAGER 0x402138F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40212B08 -- z is retail .rodata 0x40325138
// z = the .rodata FLT_MAX; w is not written.
// UPGRADED: mods -- glVertex2fv is hookable
inline void glVertex2fv(const float* v) {
    AOM_MOD_HOOK(glVertex2fv, v);
    glVertexColorPrep(0);
    ::manager::GlState* const s = glState();
    const float z = glVertex2fvDepth();
    float* const p = s->vertices[static_cast<uint32_t>(s->vertexCount)].pos;
    p[0] = v[0];
    p[1] = v[1];
    p[2] = z;
    ::manager::glEmitVertex(s->vertexCount);
}

// Exact port of glVertex3f (PREVIEW MANAGER 0x40212B80)
// UPGRADED: mods -- glVertex3f is hookable
inline void glVertex3f(float x, float y, float z) {
    AOM_MOD_HOOK(glVertex3f, x, y, z);
    glVertexColorPrep(1);
    ::manager::GlState* const s = glState();
    float* const p = s->vertices[static_cast<uint32_t>(s->vertexCount)].pos;
    p[0] = x;
    p[1] = y;
    p[2] = z;
    p[3] = 1.0f;
    ::manager::glEmitVertex(s->vertexCount);
}

// Exact port of glVertex3fv (PREVIEW MANAGER 0x40212C18): an lq, so all four words of v are taken
// (the PS2 callers pass quadword-aligned vectors; lq would drop the low address bits).
// UPGRADED: mods -- glVertex3fv is hookable
inline void glVertex3fv(const float* v) {
    AOM_MOD_HOOK(glVertex3fv, v);
    glVertexColorPrep(1);
    ::manager::GlState* const s = glState();
    std::memcpy(s->vertices[static_cast<uint32_t>(s->vertexCount)].pos, v, 16);
    ::manager::glEmitVertex(s->vertexCount);
}

// Exact port of glVertex4f (PREVIEW MANAGER 0x40212C60)
// UPGRADED: mods -- glVertex4f is hookable
inline void glVertex4f(float x, float y, float z, float w) {
    AOM_MOD_HOOK(glVertex4f, x, y, z, w);
    glVertexColorPrep(1);
    ::manager::GlState* const s = glState();
    float* const p = s->vertices[static_cast<uint32_t>(s->vertexCount)].pos;
    p[0] = x;
    p[1] = y;
    p[2] = z;
    p[3] = w;
    ::manager::glEmitVertex(s->vertexCount);
}

// Exact port of glVertex4fv (PREVIEW MANAGER 0x40212CF8): an lq, as glVertex3fv.
// UPGRADED: mods -- glVertex4fv is hookable
inline void glVertex4fv(const float* v) {
    AOM_MOD_HOOK(glVertex4fv, v);
    glVertexColorPrep(1);
    ::manager::GlState* const s = glState();
    std::memcpy(s->vertices[static_cast<uint32_t>(s->vertexCount)].pos, v, 16);
    ::manager::glEmitVertex(s->vertexCount);
}

// Exact port of glNormal4fv (PREVIEW MANAGER 0x40212788): the normal at GL state +0x80 is the
// current matrix applied to n without translation, then normalised in x, y, z; mode bit 0 set.
// UPGRADED: mods -- glNormal4fv is hookable
inline void glNormal4fv(const float* n) {
    AOM_MOD_HOOK(glNormal4fv, n);
    using namespace ::vu0;
    ::manager::GlState* const s = glState();
    const uint32_t i = glMatrixStackIndex();
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(s->normal),
                                *reinterpret_cast<const ::kernel::Mat4*>(&glMatrixStack()[i]),
                                *reinterpret_cast<const ::kernel::Mat4*>(n));
    vec4f vf5 = load(s->normal);
    const vec4f sq = vmul(vf5, vf5);
    vec4f acc = vmulabc_x(VF00, sq);
    acc = vmaddabc_y(acc, VF00, sq);
    const float len2 = vmaddbc_z(acc, VF00, sq).w;
    const float q = vrsqrt(VF00.w, len2);
    const vec4f nv = vmulq(vf5, q);
    vf5 = {nv.x, nv.y, nv.z, vf5.w};
    store(s->normal, vf5);
    *reinterpret_cast<uint64_t*>(&s->modeFlags) |= 1;
}

// Exact port of glNormal3f (PREVIEW MANAGER 0x402125B8): glNormal4fv of (x, y, z, 0).
// UPGRADED: mods -- glNormal3f is hookable
inline void glNormal3f(float x, float y, float z) {
    AOM_MOD_HOOK(glNormal3f, x, y, z);
    alignas(16) const float n[4] = {x, y, z, 0.0f};
    glNormal4fv(n);
}

// Exact port of glNormal3fv (PREVIEW MANAGER 0x40212648): glNormal4fv of (n[0], n[1], n[2], 0).
// UPGRADED: mods -- glNormal3fv is hookable
inline void glNormal3fv(const float* v) {
    AOM_MOD_HOOK(glNormal3fv, v);
    alignas(16) const float n[4] = {v[0], v[1], v[2], 0.0f};
    glNormal4fv(n);
}

// Exact port of glColor3fv (PREVIEW MANAGER 0x40212888)
// UPGRADED: mods -- glColor3fv is hookable
inline void glColor3fv(const float* v) {
    AOM_MOD_HOOK(glColor3fv, v);
    float* const c = glCurrentColor();  // GL state +0x90
    c[0] = ::vu0::ps2_fmul(v[0], 255.0f);
    c[1] = ::vu0::ps2_fmul(v[1], 255.0f);
    c[3] = 128.0f;
    c[2] = ::vu0::ps2_fmul(v[2], 255.0f);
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

// Exact port of glColor4f (PREVIEW MANAGER 0x40212910)
// UPGRADED: mods -- glColor4f is hookable
inline void glColor4f(float r, float g, float b, float a) {
    AOM_MOD_HOOK(glColor4f, r, g, b, a);
    float* const c = glCurrentColor();
    c[0] = ::vu0::ps2_fmul(r, 255.0f);
    c[3] = ::vu0::ps2_fmul(a, 128.0f);
    c[1] = ::vu0::ps2_fmul(g, 255.0f);
    c[2] = ::vu0::ps2_fmul(b, 255.0f);
    for (int i = 0; i < 4; ++i) {  // alpha is clamped to 255 too
        float f = c[i];
        if (255.0f < f) {
            c[i] = 255.0f;
            f = 255.0f;
        }
        if (f < 0.0f)
            c[i] = 0.0f;
    }
}

// Exact port of glColor4fv (PREVIEW MANAGER 0x40212990)
// UPGRADED: mods -- glColor4fv is hookable
inline void glColor4fv(const float* v) {
    AOM_MOD_HOOK(glColor4fv, v);
    float* const c = glCurrentColor();
    c[0] = ::vu0::ps2_fmul(v[0], 255.0f);
    c[1] = ::vu0::ps2_fmul(v[1], 255.0f);
    c[2] = ::vu0::ps2_fmul(v[2], 255.0f);
    c[3] = ::vu0::ps2_fmul(v[3], 128.0f);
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

// Exact port of glGetColor (PREVIEW MANAGER 0x40212D40)
// UPGRADED: mods -- glGetColor is hookable
inline void glGetColor(float* out) {
    AOM_MOD_HOOK(glGetColor, out);
    std::memcpy(out, glCurrentColor(), 16);
    out[0] = ::vu0::ps2_fmul(out[0], 0.0039215684f);  // 0x3B808080
    out[1] = ::vu0::ps2_fmul(out[1], 0.0039215684f);
    out[2] = ::vu0::ps2_fmul(out[2], 0.0039215684f);
    out[3] = ::vu0::ps2_fmul(out[3], 0.0078125f);
}

// Exact port of glTexCoord2fv (PREVIEW MANAGER 0x40212A48)
// UPGRADED: mods -- glTexCoord2fv is hookable
inline void glTexCoord2fv(const float* uv) {
    AOM_MOD_HOOK(glTexCoord2fv, uv);
    float* const st = &glCurrentTexCoord();  // GL state +0xA0
    st[0] = uv[0];
    st[2] = 1.0f;
    st[1] = uv[1];
    *reinterpret_cast<int32_t*>(st + 3) = 0;
}

// Exact port of glGetZTest (PREVIEW MANAGER 0x40212D98)
// UPGRADED: mods -- glGetZTest is hookable
inline int glGetZTest() {
    AOM_MOD_HOOK(glGetZTest);
    return glZTest();  // GL state +0x34
}

// Exact port of glGetZWrite (PREVIEW MANAGER 0x40213890)
// UPGRADED: mods -- glGetZWrite is hookable
inline int glGetZWrite() {
    AOM_MOD_HOOK(glGetZWrite);
    return glZWrite();  // +0x38
}

// Exact port of glGetLineSmooth (PREVIEW MANAGER 0x402138A0)
// UPGRADED: mods -- glGetLineSmooth is hookable
inline int glGetLineSmooth() {
    AOM_MOD_HOOK(glGetLineSmooth);
    return glLineSmooth();  // +0x20
}

enum GlCapability : std::int32_t {  // guess
    kGlCapTexture = 0,              // guess
    kGlCapDepthTest = 1,            // guess
    kGlCapDepthWrite = 2,           // guess
    kGlCapBlend = 3,                // guess
    kGlCapFog = 4,                  // guess
    kGlCapLineSmooth = 7,           // guess
    kGlCapPolygonSmooth = 8,        // guess
    kGlCapContext2 = 9,             // guess
    kGlCapLighting = 10,            // guess
    kGlCapPerspectiveDivide = 19,   // guess
    kGlCapFixedTexCoord = 20,       // guess
};

// Exact port of glEnable (PREVIEW MANAGER 0x402123B0), jump table 0x40315800. The capabilities
// are the PRIM bits glBeginWithDlLayerNo assembles (0 TME, 3 ABE, 4 FGE, 7/8 AA1 for lines/polygons,
// 9 CTXT, 20 FST), the TEST inputs (1 Z test, 2 Z write), 10 lighting (mode bit 1) and 19 the
// perspective divide of glEmitVertex.
// UPGRADED: mods -- glEnable is hookable
inline void glEnable(int cap) {
    AOM_MOD_HOOK(glEnable, cap);
    ::manager::GlState* const s = glState();
    switch (static_cast<uint32_t>(cap)) {
    case kGlCapTexture:
        s->texture = 1;
        break;
    case kGlCapDepthTest:
        s->zTest = 1;
        break;
    case kGlCapDepthWrite:
        s->zWrite = 1;
        break;
    case kGlCapBlend:
        s->blend = 1;
        break;
    case kGlCapFog:
        s->fog = 1;
        break;
    case kGlCapLineSmooth:
        s->lineSmooth = 1;
        break;
    case kGlCapPolygonSmooth:
        s->polygonSmooth = 1;
        break;
    case kGlCapContext2:
        s->context2 = 1;
        break;
    case kGlCapLighting:
        *reinterpret_cast<uint64_t*>(&s->modeFlags) = (*reinterpret_cast<uint64_t*>(&s->modeFlags) & ~2ull) | 2;
        break;
    case kGlCapPerspectiveDivide:
        s->perspectiveDivide = 1;
        break;
    case kGlCapFixedTexCoord:
        s->fixedTexCoord = 1;
        break;
    default:
        break;  // 5, 6, 11..18 and anything at or above 21
    }
}

// Exact port of glBlendFuncParticle (PREVIEW MANAGER 0x402112E8): ALPHA_1 (ALPHA_2 under CTXT) =
// (A - B) * As + Cd, FIX 0x80; mode 1 additive (A Cs, B 0), mode 2 subtractive (A 0, B Cs), any
// other mode the usual blend (A Cs, B Cd).
// UPGRADED: mods -- glBlendFuncParticle is hookable
inline void glBlendFuncParticle(int mode) {
    AOM_MOD_HOOK(glBlendFuncParticle, mode);
    uint64_t a = 0, b = 1;
    if (mode == 1) {
        b = 2;
    } else if (mode == 2) {
        a = 2;
        b = 0;
    }
    const uint32_t reg = (glAlphaContext2() != 0) ? ::kernel::gsp1::R_ALPHA_2 : ::kernel::gsp1::R_ALPHA_1;
    uint32_t* const cursor = &glRegPacketCursor();
    const uint32_t p = *cursor;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p) = a | (0x80ull << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                             (b << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                             (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT);
    *cursor = p + 8;
    *::kernel::ps2mem::ps2ptr<uint64_t>(p + 8) = reg;
    *cursor = p + 16;
}

// Exact port of glDisable (PREVIEW MANAGER 0x402124A0), jump table 0x40315860: glEnable's cells.
// UPGRADED: mods -- glDisable is hookable
inline void glDisable(int cap) {
    AOM_MOD_HOOK(glDisable, cap);
    ::manager::GlState* const s = glState();
    switch (static_cast<uint32_t>(cap)) {
    case kGlCapTexture:
        s->texture = 0;
        break;
    case kGlCapDepthTest:
        s->zTest = 0;
        break;
    case kGlCapDepthWrite:
        s->zWrite = 0;
        break;
    case kGlCapBlend:
        s->blend = 0;
        break;
    case kGlCapFog:
        s->fog = 0;
        break;
    case kGlCapLineSmooth:
        s->lineSmooth = 0;
        break;
    case kGlCapPolygonSmooth:
        s->polygonSmooth = 0;
        break;
    case kGlCapContext2:
        s->context2 = 0;
        break;
    case kGlCapLighting:
        *reinterpret_cast<uint64_t*>(&s->modeFlags) &= ~2ull;
        break;
    case kGlCapPerspectiveDivide:
        s->perspectiveDivide = 0;
        break;
    case kGlCapFixedTexCoord:
        s->fixedTexCoord = 0;
        break;
    default:
        break;
    }
}

// Exact port of glLightVector (PREVIEW MANAGER 0x40213478): column i of the light-vector matrix
// glSetLightVector stores at GL state +0x130.
// UPGRADED: mods -- glLightVector is hookable
inline void glLightVector(float* out, int i) {
    AOM_MOD_HOOK(glLightVector, out, i);
    const float* const m = &glLightVectorMatrix()->m[0][0] + i;
    out[0] = m[0];
    out[1] = m[4];
    out[2] = m[8];
}

// Exact port of glResetWithLayerNo (PREVIEW MANAGER 0x40213908): chains the GS register reset
// packet at 0x4030F1D0 into one layer.
// UPGRADED: mods -- glResetWithLayerNo is hookable
inline void glResetWithLayerNo(int layerNo) {
    AOM_MOD_HOOK(glResetWithLayerNo, layerNo);
    ::kernel::iosDlPushLayer(layerNo);
    ::kernel::iosDlChainTailCurrent(static_cast<std::int32_t>(cell::manager::glResetRegPacket));
    ::kernel::iosDlPopLayer();
}

// Exact port of glZOffset (PREVIEW MANAGER 0x40213408): the Z scale glEmitVertex applies.
// UPGRADED: mods -- glZOffset is hookable
inline void glZOffset(float val) {
    AOM_MOD_HOOK(glZOffset, val);
    glZScale() = val;  // GL state +0x41F4
}

// Exact port of glEnd (PREVIEW MANAGER 0x402110B8): closes the packet glBeginWithDlLayerNo opened
// (GIF NLOOP, DMA tag ret QWC, VIF FLUSHE + DIRECT), advances the PATH1 cursor past it, chains it
// into the current layer, draws the clipped primitives, and pops the layer.
// UPGRADED: mods -- glEnd is hookable
inline void glEnd() {
    AOM_MOD_HOOK(glEnd);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::GlState* const s = glState();
    const uint32_t cur = s->packetCursor;
    if (cur == 0)
        return;
    if (s->noPacket != 0) {
        s->packetCursor = 0;
        return;
    }
    uint32_t start = s->packetStart;
    const uint32_t nloop = (((cur - start) - 16u) >> 4) - 1u;
    *ps2ptr<uint64_t>(start + 16) = (*ps2ptr<uint64_t>(start + 16) & ~::kernel::gsp1::GIFTAG_NLOOP_MASK) |
                                    (nloop & ::kernel::gsp1::GIFTAG_NLOOP_MASK);
    start = s->packetStart;
    *ps2ptr<uint64_t>(start) = ((*ps2ptr<uint64_t>(start + 16) & ::kernel::gsp1::GIFTAG_NLOOP_MASK) + 1u) |
                               (::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT);
    *ps2ptr<uint32_t>(start + 8) = 0x10000000u;
    start = s->packetStart;
    *ps2ptr<uint32_t>(start + 12) =
        (static_cast<uint32_t>(*ps2ptr<uint64_t>(start + 16) & ::kernel::gsp1::GIFTAG_NLOOP_MASK) + 1u) |
        (::kernel::gsp1::VIF_DIRECT << ::kernel::gsp1::VIFCODE_CMD_SHIFT);
    ::kernel::iosSetPacketPtrPath1(reinterpret_cast<int32_t&>(s->packetCursor));
    ::kernel::iosDlChainTailCurrent(reinterpret_cast<int32_t&>(s->packetStart));
    s->packetCursor = 0;
    ::manager::glFlushPrimitive();
    ::kernel::iosDlPopLayer();
}

// Exact port of glVertexColorPrep (PREVIEW MANAGER 0x402113B0), unnamed FUN_402113b0
// Name invented: not in the binary
// UPGRADED: mods -- glVertexColorPrep is hookable
// Mode bit 3 = projected (1) or screen-space (0) vertex. The colour of vertex +0x41F0 is the GL
// colour, lit through the light matrices at +0x130/+0x170 when mode bits 0 (a normal), 1 (cap 10)
// and 3 are all set; st is copied when texturing is on; mode bit 0 is cleared.
inline void glVertexColorPrep(int projected) {
    AOM_MOD_HOOK(glVertexColorPrep, projected);
    using namespace ::vu0;
    ::manager::GlState* const s = glState();
    uint64_t mode = *reinterpret_cast<uint64_t*>(&s->modeFlags);
    mode = (mode & ~8ull) | (static_cast<uint64_t>(static_cast<uint32_t>(projected) & 1u) << 3);
    *reinterpret_cast<uint64_t*>(&s->modeFlags) = mode;
    uint8_t* const colour = reinterpret_cast<uint8_t*>(s->vertices[static_cast<uint32_t>(s->vertexCount)].color);
    if ((mode & 11u) == 11u) {
        vec4f vf24 = load(s->color);
        const vec4f vf25 = load(s->normal);
        const vec4f vf30 = {255.0f, 0.0f, 0.0f, 0.0f};  // qmtc2: only .x is read
        vec4f acc = vmulabc_x(load(s->lightVectorMatrix), vf25);
        acc = vmaddabc_y(acc, load(reinterpret_cast<uint8_t*>(&s->lightVectorMatrix[4])), vf25);
        acc = vmaddabc_z(acc, load(reinterpret_cast<uint8_t*>(&s->lightVectorMatrix[8])), vf25);
        vec4f vf23 = vmaddbc_w(acc, load(reinterpret_cast<uint8_t*>(&s->lightVectorMatrix[12])), VF00);
        vf23 = vmaxbc_x(vf23, VF00);
        acc = vmulabc_x(load(s->lightColorMatrix), vf23);
        acc = vmaddabc_y(acc, load(reinterpret_cast<uint8_t*>(&s->lightColorMatrix[4])), vf23);
        acc = vmaddabc_z(acc, load(reinterpret_cast<uint8_t*>(&s->lightColorMatrix[8])), vf23);
        vf23 = vmaddbc_w(acc, load(reinterpret_cast<uint8_t*>(&s->lightColorMatrix[12])), VF00);
        const vec4f lit = vmul(vf24, vf23);
        vf24 = {lit.x, lit.y, lit.z, vf24.w};
        store(colour, vminibc_x(vf24, vf30));
    } else {
        std::memcpy(colour, s->color, 16);
    }
    if (s->texture != 0) {
        float* const st = s->vertices[static_cast<uint32_t>(s->vertexCount)].texCoord;
        st[0] = s->texCoord[0];
        st[1] = s->texCoord[1];
    }
    *reinterpret_cast<uint64_t*>(&s->modeFlags) &= ~1ull;
}

namespace manager {

// Exact port of glEmitVertex (RETAIL MANAGER 0x40212578), unnamed FUN_40211788
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40211788 -- camera context matrices at +0x660 and +0x5E0
// UPGRADED: mods -- glEmitVertex is hookable
// A projected vertex (mode bit 3): current matrix, then the camera context's screen matrix (+0x660)
// with the Q divide and its clip matrix (+0x5E0) for vclipw; writes ST or UV, RGBAQ and XYZF2/XYZF3
// into the open packet and at +0x41F8+i whether glEnd must clip the primitive ending here. A
// screen-space vertex goes to renderDispListPacket. Then the vertex count advances; at 256
// the packet is closed and the primitive reopened.
inline void glEmitVertex(int32_t idx) {
    AOM_MOD_HOOK(glEmitVertex, idx);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    ::manager::GlState* const s = glState();
    uint32_t* const cursor = reinterpret_cast<uint32_t*>(&s->packetCursor);
    const uint32_t ctx = s->cameraContext.addr;
    if (ctx == 0)
        return;
    ::manager::GlVertex* const v = &s->vertices[static_cast<uint32_t>(idx)];
    if (((*reinterpret_cast<uint64_t*>(&s->modeFlags) >> 3) & 1) == 0) {
        renderDispListPacket(reinterpret_cast<uint8_t*>(v->clipPos), reinterpret_cast<uint8_t*>(v->pos),
                             reinterpret_cast<uint8_t*>(v->texCoord), reinterpret_cast<uint8_t*>(v->color));
    } else {
        alignas(16) std::int32_t screenXyz[4];
        alignas(16) std::int32_t color[4];
        alignas(16) std::uint32_t texCoord[4];
        const uint8_t* const c = ps2ptr<const uint8_t>(ctx);
        const uint8_t* const m = reinterpret_cast<const uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
        const vec4f vf23 = load(v->pos);
        vec4f vf24 = load(v->texCoord);
        const vec4f vf25 = load(v->color);
        vec4f acc = vmulabc_x(load(m), vf23);
        acc = vmaddabc_y(acc, load(m + 0x10), vf23);
        acc = vmaddabc_z(acc, load(m + 0x20), vf23);
        const vec4f vf10 = vmaddbc_w(acc, load(m + 0x30), vf23);
        acc = vmulabc_x(load(c + 0x660), vf10);
        acc = vmaddabc_y(acc, load(c + 0x670), vf10);
        acc = vmaddabc_z(acc, load(c + 0x680), vf10);
        vec4f vf27 = vmaddbc_w(acc, load(c + 0x690), vf10);
        acc = vmulabc_x(load(c + 0x5E0), vf10);
        acc = vmaddabc_y(acc, load(c + 0x5F0), vf10);
        acc = vmaddabc_z(acc, load(c + 0x600), vf10);
        const vec4f vf26 = vmaddbc_w(acc, load(c + 0x610), vf10);
        const float q = vdiv(VF00.w, vf27.w);
        store_i(color, vftoi0(vf25));
        vclipw(vf26);
        const vec4f xyz = vmulq(vf27, q);
        vf27 = {xyz.x, xyz.y, xyz.z, vmulq(VF00, q).w};
        if (s->perspectiveDivide != 0) {  // path 402117f8: st *= Q as well
            const vec4f st = vmulq(vf24, q);
            vf24 = {st.x, st.y, st.z, vf24.w};
        }
        const uint32_t cf = vu0_CF_register;  // cfc2 s0,vc18
        store(texCoord, vf24);
        const vec4i fixed = vftoi4(vf27);  // vftoi4.xyz: .w keeps the float Q
        store(v, vf26);
        screenXyz[0] = fixed.x;
        screenXyz[1] = fixed.y;
        screenXyz[2] = fixed.z;
        std::memcpy(&screenXyz[3], &vf27.w, 4);

        uint32_t p;
        if (s->texture != 0) {
            const int32_t fst = s->fixedTexCoord;
            if (fst == 0) {
                p = *cursor;
                *ps2ptr<uint64_t>(p) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 32);
                *cursor = p + 8;
                *ps2ptr<uint64_t>(p + 8) = 2;  // ST
                *cursor = p + 16;
            } else if (fst == 1) {
                // 40211a08: a1 = the buffer's own st, not the Q-scaled copy.
                ::kernel::iosFTOI4Vector(reinterpret_cast<int32_t*>(texCoord), v->texCoord);
                p = *cursor;
                *ps2ptr<uint64_t>(p) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 16);
                *cursor = p + 8;
                *ps2ptr<uint64_t>(p + 8) = 3;  // UV
                *cursor = p + 16;
            }
        }
        const int64_t r = color[0], g = color[1], b = color[2], a = color[3];
        uint64_t rgbaq = static_cast<uint64_t>(r) | static_cast<uint64_t>(g * 256) | static_cast<uint64_t>(b * 65536) |
                         static_cast<uint64_t>(a * 16777216);
        rgbaq |= (s->perspectiveDivide != 0)
                     ? (static_cast<uint64_t>(*reinterpret_cast<uint32_t*>(&screenXyz[3])) << 32)
                     : (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);
        p = *cursor;
        *ps2ptr<uint64_t>(p) = rgbaq;
        *cursor = p + 8;
        *ps2ptr<uint64_t>(p + 8) = 1;  // RGBAQ
        *cursor = p + 16;

        // 40211b08..d14 (jump table 0x403157E0 on the GS primitive): noKick = this vertex must not
        // draw; clip = glEnd clips the primitive it completes. The CF pairs/triples are the
        // planes this vertex and the previous one or two are all outside of.
        bool noKick = false, clip = false;
        const uint32_t prim = reinterpret_cast<uint32_t&>(s->gsPrim);
        switch (prim < 7 ? prim : 3u) {  // above 6: the triangle arm (40211b14 beql)
        case ::manager::kGsPrimPoint:
            if ((cf & 0x3F) != 0)
                noKick = true;
            break;
        case ::manager::kGsPrimLine:
        case ::manager::kGsPrimLineStrip:
            if (idx <= 0 || (cf & 0xFFF) == 0)
                break;
            if ((cf & 0x41) == 0x41 || (cf & 0x82) == 0x82 || (cf & 0x104) == 0x104 || (cf & 0x208) == 0x208 ||
                (cf & 0x410) == 0x410) {
                noKick = true;
                break;
            }
            clip = ((cf & 0x820) ^ 0x820) != 0;
            noKick = true;
            break;
        case ::manager::kGsPrimSprite:
            if (idx <= 0 || (cf & 0xFFF) == 0)
                break;
            noKick = true;
            break;
        case ::manager::kGsPrimTriangleFan:
            if (idx == 0 && (cf & 0x3F) != 0) {
                *reinterpret_cast<uint64_t*>(&s->modeFlags) |= ::manager::kGlModeFanCentreOutside;
                noKick = true;
            }
            if (idx >= 2 && (cf & 0xFFF) != 0) {
                if ((cf & 0x41) == 0x41 || (cf & 0x82) == 0x82 || (cf & 0x104) == 0x104 || (cf & 0x208) == 0x208 ||
                    (cf & 0x410) == 0x410 || (cf & 0x820) == 0x820)
                    clip = ((*reinterpret_cast<uint64_t*>(&s->modeFlags) >> 4) & 1) == 0;
                else
                    clip = true;
                noKick = true;
            }
            if (((*reinterpret_cast<uint64_t*>(&s->modeFlags) >> 4) & 1) == 0)
                break;
            clip = true;
            noKick = true;
            break;
        default:  // TRIANGLE, TRIANGLE_STRIP
            if (idx < 2 || (cf & 0x3FFFF) == 0)
                break;
            if ((cf & 0x1041) == 0x1041 || (cf & 0x2082) == 0x2082 || (cf & 0x4104) == 0x4104 ||
                (cf & 0x8208) == 0x8208 || (cf & 0x10410) == 0x10410) {
                noKick = true;
                break;
            }
            clip = ((cf & 0x20820) ^ 0x20820) != 0;
            noKick = true;
            break;
        }
        const int32_t run = s->noKickCount;
        if (run > 0)
            noKick = true;
        uint64_t reg = 4;  // XYZF2
        if (noKick) {
            if (run > 0)
                s->noKickCount = run - 1;
            reg = 12;  // XYZF3
        }
        // 40211d48..d9c: Z = (z >> 4) * the Z scale at +0x41F4, as an unsigned 32-bit integer.
        const float zf = ps2_fmul(static_cast<float>(screenXyz[2] >> 4), s->zOffset);
        uint32_t z;
        if (2147483648.0f <= zf)
            z = static_cast<uint32_t>(ps2_cvt_w_s(ps2_fsub(zf, 2147483648.0f))) | 0x80000000u;
        else
            z = static_cast<uint32_t>(ps2_cvt_w_s(zf));
        const uint64_t xyzf = static_cast<uint64_t>(static_cast<int64_t>(screenXyz[0])) |
                              (static_cast<uint64_t>(s->fogFactor) << 56) | (static_cast<uint64_t>(z) << 32) |
                              static_cast<uint64_t>(static_cast<int64_t>(screenXyz[1]) * 65536);
        p = *cursor;
        *ps2ptr<uint64_t>(p) = xyzf;
        *cursor = p + 8;
        *ps2ptr<uint64_t>(p + 8) = reg;
        *cursor = p + 16;
        s->vertexClip[idx] = static_cast<std::int8_t>(clip);
    }
    const int32_t n = s->vertexCount + 1;
    s->vertexCount = n;
    if (n >= 256) {
        ::glEnd();
        const int32_t type = s->primType;
        glBeginWithDlLayerNo(type, ::kernel::iosDlGetLayer());
    }
}

}  // namespace manager

void glDrawLineStrip(const float* verts, int32_t count, const float* matrix, const float* color, int32_t zTest);

#include "gl_state.h"
// glEnd's clip path, so every user of gl.h has the whole of it.
#include "gl_flush_primitive.h"
#include "gl_transform_clip_vertices.h"
#include "transform_vertex_pipeline.h"
#include "transformed_vertex_submit.h"
// === end transitional wrapper ===
