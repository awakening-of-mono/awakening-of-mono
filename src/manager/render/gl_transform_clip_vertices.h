#pragma once
#include "../manager_cells_scalar.h"
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "copy_interpolated_vertex_quads.h"
#include "gl_state_struct.h"

namespace manager {

inline void submitTransformedVerticesVariant(uint8_t* buf);  // 0x40210630

// Exact port of glTransformClipVertices (RETAIL MANAGER 0x40211808), unnamed FUN_40210a18
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40210A18 -- view x scissor clip is at camera context +0x5E0
// UPGRADED: mods -- glTransformClipVertices is hookable
// Clips the line in `in` (two vertices, SoA rows as glFlushPrimitive lays them out) against the
// six planes of the clip matrix at camera context +0x5E0, ping-ponging between `in` and `out`.
// Plane order and the clip-flag bit of each plane: 0x4031EB60; the sign of w per bit: 0x4031EB78.
inline void glTransformClipVertices(uint8_t* in, uint8_t* out) {
    AOM_MOD_HOOK(glTransformClipVertices, in, out);
    using namespace ::vu0;
    uint8_t* srcPoly = in;   // 40210a58
    uint8_t* dstPoly = out;  // 40210a5c
    const uint8_t* const m = reinterpret_cast<const uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const uint8_t* const c =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(*reinterpret_cast<const uint32_t*>(glState()) + 0x5E0u);
    const vec4f vf11 = load(m), vf12 = load(m + 0x10), vf13 = load(m + 0x20), vf14 = load(m + 0x30);
    const vec4f vf15 = load(c), vf16 = load(c + 0x10), vf17 = load(c + 0x20), vf18 = load(c + 0x30);
    uint8_t* poly = srcPoly;
    for (uint32_t plane = 0; plane < 6; ++plane) {
        const uint32_t bit = glClipPlaneBitTable()[plane];
        const uint32_t cur = 1u << bit;    // a0: the second vertex outside this plane
        const uint32_t prev = cur << 6;    // t4: the first vertex outside it
        const uint32_t both = prev | cur;  // t1
        const uint32_t axis = bit >> 1;    // t0
        const float sign = glClipPlaneSignTable()[bit & 1u];
        vec4f vf27 = load(poly + 0x180);  // object -> clip space through both matrices
        {
            vec4f acc = vmulabc_x(vf11, vf27);
            acc = vmaddabc_y(acc, vf12, vf27);
            acc = vmaddabc_z(acc, vf13, vf27);
            vf27 = vmaddbc_w(acc, vf14, vf27);
            acc = vmulabc_x(vf15, vf27);
            acc = vmaddabc_y(acc, vf16, vf27);
            acc = vmaddabc_z(acc, vf17, vf27);
            vf27 = vmaddbc_w(acc, vf18, vf27);
        }
        vclipw(vf27);
        store(poly, vf27);
        vf27 = load(poly + 0x190);  // object -> clip space through both matrices
        {
            vec4f acc = vmulabc_x(vf11, vf27);
            acc = vmaddabc_y(acc, vf12, vf27);
            acc = vmaddabc_z(acc, vf13, vf27);
            vf27 = vmaddbc_w(acc, vf14, vf27);
            acc = vmulabc_x(vf15, vf27);
            acc = vmaddabc_y(acc, vf16, vf27);
            acc = vmaddabc_z(acc, vf17, vf27);
            vf27 = vmaddbc_w(acc, vf18, vf27);
        }
        vclipw(vf27);
        store(poly + 16, vf27);
        uint32_t cf = vu0_CF_register;  // 40210b4c cfc2 a1,vc18
        if (cf == 0xFFF) {
            submitTransformedVerticesVariant(poly);
            return;
        }
        if ((cf & 0x41) == 0x41 || (cf & 0x82) == 0x82 || (cf & 0x104) == 0x104 || (cf & 0x208) == 0x208 ||
            (cf & 0x410) == 0x410 || (cf & 0x820) == 0x820)
            return;  // both ends outside one plane
        cf &= both;
        if (cf == 0)
            continue;
        float curDist =
            ps2_fsub(*reinterpret_cast<float*>(poly + axis * 4u), ps2_fmul(*reinterpret_cast<float*>(poly + 12), sign));
        if (curDist < 0.0f)
            curDist = -curDist;
        float nextDist = ps2_fsub(*reinterpret_cast<float*>(poly + axis * 4u + 16),
                                  ps2_fmul(*reinterpret_cast<float*>(poly + 28), sign));
        if (nextDist < 0.0f)
            nextDist = -nextDist;
        uint8_t* next;  // v0 at 40210d8c: the buffer that becomes `out`
        if (cf == cur) {
            copyInterpolatedVertexQuads(dstPoly, poly, 0);
            const float t = ps2_div(curDist, ps2_fadd(curDist, nextDist));
            const int32_t k = *reinterpret_cast<int32_t*>(dstPoly + 0x780);
            uint8_t* const d = dstPoly + k * 16;
            store(d + 0x180,
                  vadd(load(srcPoly + 0x180), vmulbc_x(vsub(load(srcPoly + 0x190), load(srcPoly + 0x180)), qmtc2(t))));
            store(d + 0x480,
                  vadd(load(srcPoly + 0x480), vmulbc_x(vsub(load(srcPoly + 0x490), load(srcPoly + 0x480)), qmtc2(t))));
            store(d + 0x600,
                  vadd(load(srcPoly + 0x600), vmulbc_x(vsub(load(srcPoly + 0x610), load(srcPoly + 0x600)), qmtc2(t))));
            *reinterpret_cast<int32_t*>(dstPoly + 0x780) = k + 1;
            next = srcPoly;
        } else if (cf == prev) {
            const float t = ps2_div(curDist, ps2_fadd(curDist, nextDist));
            const int32_t k = *reinterpret_cast<int32_t*>(dstPoly + 0x780);
            uint8_t* const d = dstPoly + k * 16;
            store(d + 0x180,
                  vadd(load(poly + 0x180), vmulbc_x(vsub(load(poly + 0x190), load(poly + 0x180)), qmtc2(t))));
            store(d + 0x480,
                  vadd(load(poly + 0x480), vmulbc_x(vsub(load(poly + 0x490), load(poly + 0x480)), qmtc2(t))));
            store(d + 0x600,
                  vadd(load(poly + 0x600), vmulbc_x(vsub(load(poly + 0x610), load(poly + 0x600)), qmtc2(t))));
            *reinterpret_cast<int32_t*>(dstPoly + 0x780) = k + 1;
            copyInterpolatedVertexQuads(dstPoly, srcPoly, 1);
            next = srcPoly;
        } else {
            next = poly;
        }
        poly = dstPoly;
        dstPoly = next;
        srcPoly = poly;
        *reinterpret_cast<int32_t*>(next + 0x780) = 0;
        poly = srcPoly;
    }
    submitTransformedVerticesVariant(poly);
}

}  // namespace manager
