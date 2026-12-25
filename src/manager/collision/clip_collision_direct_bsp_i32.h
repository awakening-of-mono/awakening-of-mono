#pragma once

#include <cstdint>
#include <cstring>

#include "../../gamecore/player/clip_coll_direct_leaf_tests.h"  // leaf clipCollDirectTestLeafI32 + ccd_* helpers
#include "../../kernel/math/vu0_intrinsics.h"
#include "collision_db_header_struct.h"

// Exact port of clipCollDirectTraverseBspI32 (RETAIL MANAGER 0x402B1E78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A5478 -- order test segB <= segA (was <); split t -/+ 0.0f
// UPGRADED: mods -- clipCollDirectTraverseBspI32 is hookable
extern "C" inline int32_t clipCollDirectTraverseBspI32(int32_t* out, float* segA, float* segB, uint8_t* desc,
                                                       uint8_t* node, uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTraverseBspI32, out, segA, segB, desc, node, params);
    using namespace vu0;
    // dst = x*t + y*(1-t) on xyz, dst.w = x.w (qmtc2 vf7 / vsubbc.w.x vf8 / vmulabc / vmaddbc.xyz.w).
    const auto split = [](float* dst, const float* x, const float* y, float t) {
        store(dst, vmove_xyz(load(x), vmaddbc_w(vmulabc_x(load(x), qmtc2(t)), load(y), vsubbc_x(VF00, qmtc2(t)))));
    };
    const int32_t axis = reinterpret_cast<const ::manager::CollisionDbWideNode*>(node)->axis;
    const float a = segA[axis];  // f4
    const float b = segB[axis];  // f3
    const float plane = reinterpret_cast<const ::manager::CollisionDbWideNode*>(node)->split;
    const float scale = reinterpret_cast<const ::gamecore::player_clipcolldirect_re::ccd_paramBlk*>(params)->scale;
    const uint8_t* const nodeBase = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->nodes));
    const auto child = [&](int32_t idx) { return const_cast<uint8_t*>(nodeBase + static_cast<size_t>(idx) * 16); };
    const int32_t lo = reinterpret_cast<const ::manager::CollisionDbWideNode*>(node)->lowChild;
    const int32_t hi = reinterpret_cast<const ::manager::CollisionDbWideNode*>(node)->highChild;
    float descHiEnd[4], descHiStart[4], descLoEnd[4], descLoStart[4], ascLoEnd[4], ascLoStart[4], ascHiEnd[4],
        ascHiStart[4];

    if (b <= a) {
        // Far side first: the +0xC child, entered when either end is at or above the plane.
        const float p = ::vu0::ps2_fmul(plane, scale);
        const bool aHi = p <= a, bHi = p <= b;
        int32_t r = 0;
        if (aHi || bHi) {
            if (hi < 0) {
                r = clipCollDirectTestLeafI32(out, segA, segB, desc, (hi << 1) >> 1, params);
            } else if (!aHi) {
                split(descHiStart, segB, segA,
                      ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
                r = clipCollDirectTraverseBspI32(out, descHiStart, segB, desc, child(hi), params);
            } else if (!bHi) {
                split(descHiEnd, segA, segB,
                      ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
                r = clipCollDirectTraverseBspI32(out, segA, descHiEnd, desc, child(hi), params);
            } else {
                r = clipCollDirectTraverseBspI32(out, segA, segB, desc, child(hi), params);
            }
        }
        if (r != 0)
            return 1;
        const float q = ::vu0::ps2_fmul(plane, scale);
        const bool aLo = a <= q, bLo = b <= q;
        r = 0;
        if (aLo || bLo) {
            if (lo < 0) {
                r = clipCollDirectTestLeafI32(out, segA, segB, desc, (lo << 1) >> 1, params);
            } else if (!aLo) {
                split(descLoStart, segA, segB,
                      ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(q, b), ::vu0::ps2_fsub(a, b)), 0.0f));
                r = clipCollDirectTraverseBspI32(out, descLoStart, segB, desc, child(lo), params);
            } else if (!bLo) {
                split(descLoEnd, segB, segA,
                      ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(q, a), ::vu0::ps2_fsub(b, a)), 0.0f));
                r = clipCollDirectTraverseBspI32(out, segA, descLoEnd, desc, child(lo), params);
            } else {
                r = clipCollDirectTraverseBspI32(out, segA, segB, desc, child(lo), params);
            }
        }
        return r != 0 ? 1 : 0;
    }

    // segA below segB on the axis: the +0x8 child first.
    const float p = ::vu0::ps2_fmul(plane, scale);
    const bool aLo = a <= p, bLo = b <= p;
    int32_t r = 0;
    if (aLo || bLo) {
        if (lo < 0) {
            r = clipCollDirectTestLeafI32(out, segA, segB, desc, (lo << 1) >> 1, params);
        } else if (!aLo) {
            split(ascLoStart, segA, segB,
                  ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
            r = clipCollDirectTraverseBspI32(out, ascLoStart, segB, desc, child(lo), params);
        } else if (!bLo) {
            split(ascLoEnd, segB, segA,
                  ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
            r = clipCollDirectTraverseBspI32(out, segA, ascLoEnd, desc, child(lo), params);
        } else {
            r = clipCollDirectTraverseBspI32(out, segA, segB, desc, child(lo), params);
        }
    }
    if (r != 0)
        return 1;
    const float q = ::vu0::ps2_fmul(plane, scale);
    const bool aHi = q <= a, bHi = q <= b;
    r = 0;
    if (aHi || bHi) {
        if (hi < 0) {
            r = clipCollDirectTestLeafI32(out, segA, segB, desc, (hi << 1) >> 1, params);
        } else if (!aHi) {
            split(ascHiStart, segB, segA,
                  ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(q, a), ::vu0::ps2_fsub(b, a)), 0.0f));
            r = clipCollDirectTraverseBspI32(out, ascHiStart, segB, desc, child(hi), params);
        } else if (!bHi) {
            split(ascHiEnd, segA, segB,
                  ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(q, b), ::vu0::ps2_fsub(a, b)), 0.0f));
            r = clipCollDirectTraverseBspI32(out, segA, ascHiEnd, desc, child(hi), params);
        } else {
            r = clipCollDirectTraverseBspI32(out, segA, segB, desc, child(hi), params);
        }
    }
    return r != 0 ? 1 : 0;
}
