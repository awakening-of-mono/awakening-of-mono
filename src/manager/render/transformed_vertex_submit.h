#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/render/dl_backend.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "gl.h"

namespace manager {

// Exact port of submitTransformedVertices (RETAIL MANAGER 0x40210BE8), unnamed FUN_4020fdf8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020FDF8 -- view x clip x screen is at camera context +0x660
// UPGRADED: mods -- submitTransformedVertices is hookable
// Draws the clipped polygon in `buf` (SoA rows, count at +0x780) as a triangle fan in a packet
// of its own.
inline void submitTransformedVertices(uint8_t* buf) {
    AOM_MOD_HOOK(submitTransformedVertices, buf);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    if (*reinterpret_cast<int32_t*>(buf + 0x780) < 3)
        return;
    glBeginWithDlLayerNo(6, ::kernel::iosDlGetLayer());
    ::manager::GlState* const s = glState();
    uint32_t* const cursor = reinterpret_cast<uint32_t*>(&s->packetCursor);
    const uint8_t* const m = reinterpret_cast<const uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const uint8_t* const c =
        reinterpret_cast<const uint8_t*>(ps2ptr<const ::manager::CameraContext>(s->cameraContext.addr)->matrix660);
    const vec4f vf11 = load(m), vf12 = load(m + 0x10), vf13 = load(m + 0x20), vf14 = load(m + 0x30);
    const vec4f vf19 = load(c), vf20 = load(c + 0x10), vf21 = load(c + 0x20), vf22 = load(c + 0x30);
    alignas(16) std::int32_t screenXyz[4];
    alignas(16) std::int32_t color[4];
    alignas(16) std::uint32_t texCoord[4];
    for (int32_t i = 0; i < *reinterpret_cast<int32_t*>(buf + 0x780); ++i) {
        uint8_t* const v = buf + i * 16;
        vec4f vf27 = load(v + 0x180);
        vec4f vf28 = load(v + 0x480);
        const vec4f vf29 = load(v + 0x600);
        vec4f acc = vmulabc_x(vf11, vf27);
        acc = vmaddabc_y(acc, vf12, vf27);
        acc = vmaddabc_z(acc, vf13, vf27);
        vf27 = vmaddbc_w(acc, vf14, vf27);
        acc = vmulabc_x(vf19, vf27);
        acc = vmaddabc_y(acc, vf20, vf27);
        acc = vmaddabc_z(acc, vf21, vf27);
        vf27 = vmaddbc_w(acc, vf22, vf27);
        const float q = vdiv(VF00.w, vf27.w);
        vf28.z = VF00.w;  // vmr32.zw vf28,vf0
        vf28.w = VF00.x;
        const vec4f p = vmulq(vf27, q);
        vf27 = {p.x, p.y, p.z, vf27.w};
        if (s->perspectiveDivide != 0) {
            const vec4f st = vmulq(vf28, q);
            vf28 = {st.x, st.y, st.z, vf28.w};
        }
        store_i(screenXyz, vftoi4(vf27));
        store(texCoord, vf28);
        store_i(color, vftoi0(vf29));
        uint32_t qbits;  // cfc2 vc22, the Q register
        std::memcpy(&qbits, &q, 4);

        uint32_t pc;
        if (s->texture != 0) {
            const int32_t fst = s->fixedTexCoord;
            if (fst == 0) {
                pc = *cursor;
                *ps2ptr<uint64_t>(pc) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 32);
                *cursor = pc + 8;
                *ps2ptr<uint64_t>(pc + 8) = 2;  // ST
                *cursor = pc + 16;
            } else if (fst == 1) {
                ::kernel::iosFTOI4Vector(reinterpret_cast<int32_t*>(texCoord),
                                         reinterpret_cast<const float*>(buf + 0x480 + i * 16));
                pc = *cursor;
                *ps2ptr<uint64_t>(pc) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 16);
                *cursor = pc + 8;
                *ps2ptr<uint64_t>(pc + 8) = 3;  // UV
                *cursor = pc + 16;
            }
        }
        const int64_t r = color[0], g = color[1], b = color[2], a = color[3];
        uint64_t rgbaq = static_cast<uint64_t>(r) | static_cast<uint64_t>(g * 256) | static_cast<uint64_t>(b * 65536) |
                         static_cast<uint64_t>(a * 16777216);
        rgbaq |= (s->perspectiveDivide != 0) ? (static_cast<uint64_t>(qbits) << 32)
                                             : (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);
        pc = *cursor;
        *ps2ptr<uint64_t>(pc) = rgbaq;
        *cursor = pc + 8;
        *ps2ptr<uint64_t>(pc + 8) = 1;  // RGBAQ
        *cursor = pc + 16;

        const float zf = ps2_fmul(static_cast<float>(screenXyz[2] >> 4), s->zOffset);
        uint32_t z;
        if (2147483648.0f <= zf)
            z = static_cast<uint32_t>(ps2_cvt_w_s(ps2_fsub(zf, 2147483648.0f))) | 0x80000000u;
        else
            z = static_cast<uint32_t>(ps2_cvt_w_s(zf));
        const uint64_t xyzf = static_cast<uint64_t>(static_cast<int64_t>(screenXyz[0])) |
                              (static_cast<uint64_t>(s->fogFactor) << 56) | (static_cast<uint64_t>(z) << 32) |
                              static_cast<uint64_t>(static_cast<int64_t>(screenXyz[1]) * 65536);
        pc = *cursor;
        *ps2ptr<uint64_t>(pc) = xyzf;
        *cursor = pc + 8;
        *ps2ptr<uint64_t>(pc + 8) = 4;  // XYZF2
        *cursor = pc + 16;
    }
    ::glEnd();
}

}  // namespace manager

#include <cstdint>
#include <cstring>

namespace manager {

// Exact port of submitTransformedVerticesVariant (RETAIL MANAGER 0x40211420), unnamed FUN_40210630
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40210630 -- view x clip x screen is at camera context +0x660
// UPGRADED: mods -- submitTransformedVerticesVariant is hookable
// Draws the clipped line in `buf` (SoA rows, count at +0x780) as GL lines in a packet of its own.
// Unlike the polygon submit it takes any count, scales only s and q (not t) by Q, and converts
// only x, y, z to 12.4.
inline void submitTransformedVerticesVariant(uint8_t* buf) {
    AOM_MOD_HOOK(submitTransformedVerticesVariant, buf);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    glBeginWithDlLayerNo(1, ::kernel::iosDlGetLayer());
    ::manager::GlState* const s = glState();
    uint32_t* const cursor = reinterpret_cast<uint32_t*>(&s->packetCursor);
    const uint8_t* const c =
        reinterpret_cast<const uint8_t*>(ps2ptr<const ::manager::CameraContext>(s->cameraContext.addr)->matrix660);
    const vec4f vf19 = load(c), vf20 = load(c + 0x10), vf21 = load(c + 0x20), vf22 = load(c + 0x30);
    alignas(16) std::int32_t screenXyz[4];
    alignas(16) std::int32_t color[4];
    alignas(16) std::uint32_t texCoord[4];
    for (int32_t i = 0; i < *reinterpret_cast<int32_t*>(buf + 0x780); ++i) {
        uint8_t* const v = buf + i * 16;
        const uint8_t* const m = reinterpret_cast<const uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
        vec4f vf27 = load(v + 0x180);
        vec4f vf28 = load(v + 0x480);
        const vec4f vf29 = load(v + 0x600);
        vec4f acc = vmulabc_x(load(m), vf27);
        acc = vmaddabc_y(acc, load(m + 0x10), vf27);
        acc = vmaddabc_z(acc, load(m + 0x20), vf27);
        vf27 = vmaddbc_w(acc, load(m + 0x30), vf27);
        acc = vmulabc_x(vf19, vf27);
        acc = vmaddabc_y(acc, vf20, vf27);
        acc = vmaddabc_z(acc, vf21, vf27);
        vf27 = vmaddbc_w(acc, vf22, vf27);
        const float q = vdiv(VF00.w, vf27.w);
        vf28.z = VF00.w;  // vmr32.zw vf28,vf0
        vf28.w = VF00.x;
        const vec4f p = vmulq(vf27, q);
        vf27 = {p.x, p.y, p.z, vf27.w};
        if (s->perspectiveDivide != 0) {  // 40210734 vmulq.xz
            const vec4f st = vmulq(vf28, q);
            vf28 = {st.x, vf28.y, st.z, vf28.w};
        }
        const vec4i fixed = vftoi4(vf27);  // vftoi4.xyz
        screenXyz[0] = fixed.x;
        screenXyz[1] = fixed.y;
        screenXyz[2] = fixed.z;
        std::memcpy(&screenXyz[3], &vf27.w, 4);
        store(texCoord, vf28);
        store_i(color, vftoi0(vf29));
        uint32_t qbits;  // cfc2 vc22, the Q register
        std::memcpy(&qbits, &q, 4);

        uint32_t pc;
        if (s->texture != 0) {
            const int32_t fst = s->fixedTexCoord;
            if (fst == 0) {
                pc = *cursor;
                *ps2ptr<uint64_t>(pc) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 32);
                *cursor = pc + 8;
                *ps2ptr<uint64_t>(pc + 8) = 2;  // ST
                *cursor = pc + 16;
            } else if (fst == 1) {
                ::kernel::iosFTOI4Vector(reinterpret_cast<int32_t*>(texCoord),
                                         reinterpret_cast<const float*>(buf + 0x480 + i * 16));
                pc = *cursor;
                *ps2ptr<uint64_t>(pc) = static_cast<uint64_t>(texCoord[0]) | (static_cast<uint64_t>(texCoord[1]) << 16);
                *cursor = pc + 8;
                *ps2ptr<uint64_t>(pc + 8) = 3;  // UV
                *cursor = pc + 16;
            }
        }
        const int64_t r = color[0], g = color[1], b = color[2], a = color[3];
        uint64_t rgbaq = static_cast<uint64_t>(r) | static_cast<uint64_t>(g * 256) | static_cast<uint64_t>(b * 65536) |
                         static_cast<uint64_t>(a * 16777216);
        rgbaq |= (s->perspectiveDivide != 0) ? (static_cast<uint64_t>(qbits) << 32)
                                             : (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);
        pc = *cursor;
        *ps2ptr<uint64_t>(pc) = rgbaq;
        *cursor = pc + 8;
        *ps2ptr<uint64_t>(pc + 8) = 1;  // RGBAQ
        *cursor = pc + 16;

        const float zf = ps2_fmul(static_cast<float>(screenXyz[2] >> 4), s->zOffset);
        uint32_t z;
        if (2147483648.0f <= zf)
            z = static_cast<uint32_t>(ps2_cvt_w_s(ps2_fsub(zf, 2147483648.0f))) | 0x80000000u;
        else
            z = static_cast<uint32_t>(ps2_cvt_w_s(zf));
        const uint64_t xyzf = static_cast<uint64_t>(static_cast<int64_t>(screenXyz[0])) |
                              (static_cast<uint64_t>(s->fogFactor) << 56) | (static_cast<uint64_t>(z) << 32) |
                              static_cast<uint64_t>(static_cast<int64_t>(screenXyz[1]) * 65536);
        pc = *cursor;
        *ps2ptr<uint64_t>(pc) = xyzf;
        *cursor = pc + 8;
        *ps2ptr<uint64_t>(pc + 8) = 4;  // XYZF2
        *cursor = pc + 16;
    }
    ::glEnd();
}

}  // namespace manager
