#pragma once
#include "../manager_cells_scalar.h"
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "copy_interpolated_vertex_quads.h"
#include "gl_state_struct.h"

namespace manager {

inline void submitTransformedVertices(uint8_t* buf);  // 0x4020FDF8

// Exact port of transformVertexPipeline (RETAIL MANAGER 0x40210FD0), unnamed FUN_402101e0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402101E0 -- view x scissor clip is at camera context +0x5E0
// UPGRADED: mods -- transformVertexPipeline is hookable
// Sutherland-Hodgman: clips the polygon in `in` against the six planes of the clip matrix at camera
// context +0x5E0 (order and flag bits 0x4031EB60, w sign 0x4031EB78), ping-ponging with `out`,
// then submits the result as a fan.
inline void transformVertexPipeline(uint8_t* in, uint8_t* out) {
    AOM_MOD_HOOK(transformVertexPipeline, in, out);
    using namespace ::vu0;
    uint8_t* srcPoly = in;
    uint8_t* dstPoly = out;
    const uint8_t* const m = reinterpret_cast<const uint8_t*>(&glMatrixStack()[glMatrixStackIndex()]);
    const uint8_t* const c =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(*reinterpret_cast<const uint32_t*>(glState()) + 0x5E0u);
    const vec4f vf11 = load(m), vf12 = load(m + 0x10), vf13 = load(m + 0x20), vf14 = load(m + 0x30);
    const vec4f vf15 = load(c), vf16 = load(c + 0x10), vf17 = load(c + 0x20), vf18 = load(c + 0x30);
    for (uint32_t plane = 0; plane < 6; ++plane) {
        const uint32_t bit = glClipPlaneBitTable()[plane];
        const uint32_t cur = 1u << bit;
        const uint32_t both = (cur << 6) | cur;  // s7
        const uint32_t axis = bit >> 1;          // s3
        const float sign = glClipPlaneSignTable()[bit & 1u];
        vec4f vf27 = load(srcPoly + 0x180);  // object -> clip space through both matrices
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
        store(srcPoly, vf27);
        float curDist = ps2_fsub(*reinterpret_cast<float*>(srcPoly + axis * 4u),
                                 ps2_fmul(*reinterpret_cast<float*>(srcPoly + 12), sign));
        if (curDist < 0.0f)
            curDist = -curDist;
        *reinterpret_cast<int32_t*>(dstPoly + 0x780) = 0;
        uint8_t* poly = srcPoly;
        if (*reinterpret_cast<int32_t*>(poly + 0x780) > 0) {
            int32_t vertIdx = 0;
            do {
                uint8_t* const t0 = poly;
                const int32_t nextIdx = vertIdx + 1;
                const int32_t j = nextIdx % *reinterpret_cast<int32_t*>(t0 + 0x780);  // the next vertex, wrapping
                uint8_t* const vj = t0 + j * 16;
                vf27 = load(vj + 0x180);  // object -> clip space through both matrices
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
                store(vj, vf27);
                const uint32_t cf = vu0_CF_register & both;
                const float prevDist = curDist;  // the distance of vertex s1
                curDist = ps2_fsub(*reinterpret_cast<float*>(vj + axis * 4u),
                                   ps2_fmul(*reinterpret_cast<float*>(vj + 12), sign));
                if (curDist < 0.0f)
                    curDist = -curDist;
                if (cf == 0) {
                    copyInterpolatedVertexQuads(dstPoly, t0, static_cast<uint32_t>(vertIdx));
                    poly = srcPoly;
                } else if (cf == cur) {  // s1 inside, j outside: keep s1, then the crossing
                    copyInterpolatedVertexQuads(dstPoly, t0, static_cast<uint32_t>(vertIdx));
                    const float t = ps2_div(prevDist, ps2_fadd(prevDist, curDist));
                    uint8_t* const a = srcPoly + vertIdx * 16;
                    uint8_t* const b = srcPoly + j * 16;
                    const int32_t k = *reinterpret_cast<int32_t*>(dstPoly + 0x780);
                    uint8_t* const d = dstPoly + k * 16;
                    store(d + 0x180, vadd(load(a + 0x180), vmulbc_x(vsub(load(b + 0x180), load(a + 0x180)), qmtc2(t))));
                    store(d + 0x480, vadd(load(a + 0x480), vmulbc_x(vsub(load(b + 0x480), load(a + 0x480)), qmtc2(t))));
                    store(d + 0x600, vadd(load(a + 0x600), vmulbc_x(vsub(load(b + 0x600), load(a + 0x600)), qmtc2(t))));
                    *reinterpret_cast<int32_t*>(dstPoly + 0x780) = k + 1;
                    poly = srcPoly;
                } else if (cf == (cur << 6)) {  // s1 outside, j inside: the crossing only
                    const float t = ps2_div(curDist, ps2_fadd(prevDist, curDist));
                    uint8_t* const a = t0 + vertIdx * 16;
                    const int32_t k = *reinterpret_cast<int32_t*>(dstPoly + 0x780);
                    uint8_t* const d = dstPoly + k * 16;
                    store(d + 0x180,
                          vadd(load(vj + 0x180), vmulbc_x(vsub(load(a + 0x180), load(vj + 0x180)), qmtc2(t))));
                    store(d + 0x480,
                          vadd(load(vj + 0x480), vmulbc_x(vsub(load(a + 0x480), load(vj + 0x480)), qmtc2(t))));
                    store(d + 0x600,
                          vadd(load(vj + 0x600), vmulbc_x(vsub(load(a + 0x600), load(vj + 0x600)), qmtc2(t))));
                    *reinterpret_cast<int32_t*>(dstPoly + 0x780) = k + 1;
                    poly = srcPoly;
                }
                vertIdx = nextIdx;
            } while (vertIdx < *reinterpret_cast<int32_t*>(poly + 0x780));
        }
        // 402105c8..e4: swap, and empty the buffer just consumed.
        uint8_t* const consumed = poly;
        srcPoly = dstPoly;
        dstPoly = consumed;
        *reinterpret_cast<int32_t*>(consumed + 0x780) = 0;
    }
    submitTransformedVertices(srcPoly);
}

}  // namespace manager
