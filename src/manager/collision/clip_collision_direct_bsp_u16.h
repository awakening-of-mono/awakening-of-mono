#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f, load, store
#include "../../kernel/memory/ps2_memory.h"
#include "collision_db_header_struct.h"

// Leaf intersector B and the self-recursion link names (bodies elsewhere in the
// AOM_PLAYER1 TU). extern "C" preserves the FUN_* link names the dispatcher uses.
extern "C" int32_t clipCollDirectTestLeafU16(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                             uint8_t* params);  // leaf B
extern "C" int32_t clipCollDirectTraverseBspU16(int32_t* out, float* segA, float* segB, uint8_t* desc, uint8_t* node,
                                                uint8_t* params);  // BSP B (self)

// Exact port of clipCollDirectTraverseBspU16 (RETAIL MANAGER 0x402B2A38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A5FC0 -- order test segB <= segA (was <); split t -/+ 0.0f
// UPGRADED: mods -- clipCollDirectTraverseBspU16 is hookable
extern "C" inline int32_t clipCollDirectTraverseBspU16(int32_t* out, float* segA, float* segB, uint8_t* desc,
                                                       uint8_t* node, uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTraverseBspU16, out, segA, segB, desc, node, params);
    using namespace vu0;
    // dst = x*t + y*(1-t) on xyz, dst.w = x.w (qmtc2 vf7 / vsubbc.w.x vf8 / vmulabc / vmaddbc.xyz.w).
    const auto split = [](float* dst, const float* x, const float* y, float t) {
        store(dst, vmove_xyz(load(x), vmaddbc_w(vmulabc_x(load(x), qmtc2(t)), load(y), vsubbc_x(VF00, qmtc2(t)))));
    };
    // node: +0 plane; +4 word = axis (bits 0-1) | lo index (2-15) | lo-leaf (16) | hi index (17-30) | hi-leaf (31).
    const uint32_t word = reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->packed;
    const int32_t axis = static_cast<int32_t>(word & 3u);
    const float a = segA[axis];  // f4
    const float b = segB[axis];  // f3
    const float plane = reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->split;
    const float scale = reinterpret_cast<const ::gamecore::player_clipcolldirect_re::ccd_paramBlk*>(params)->scale;
    const uint8_t* const nodeBase = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->nodes));
    const auto child = [&](int32_t idx) { return const_cast<uint8_t*>(nodeBase + static_cast<size_t>(idx) * 8); };
    const int32_t lo =
        static_cast<int32_t>((word >> ::manager::kCollisionNodeLoShift) & ::manager::kCollisionNodeChildMask);
    const int32_t hi =
        static_cast<int32_t>((word >> ::manager::kCollisionNodeHiShift) & ::manager::kCollisionNodeChildMask);
    const bool loLeaf = ((word >> ::manager::kCollisionNodeLoLeafShift) & 1u) != 0;
    const bool hiLeaf = static_cast<int32_t>(word) < 0;
    float descHiEnd[4], descHiStart[4], descLoEnd[4], descLoStart[4], ascLoEnd[4], ascLoStart[4], ascHiEnd[4],
        ascHiStart[4];

    if (b <= a) {
        // Far side first: the hi child, entered when either end is at or above the plane.
        const float p = ::vu0::ps2_fmul(plane, scale);
        const bool aHi = p <= a, bHi = p <= b;
        int32_t r = 0;
        if (aHi || bHi) {
            if (hiLeaf) {
                r = clipCollDirectTestLeafU16(out, segA, segB, desc, hi, params);
            } else if (!aHi) {
                split(descHiStart, segB, segA,
                      ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
                r = clipCollDirectTraverseBspU16(out, descHiStart, segB, desc, child(hi), params);
            } else if (!bHi) {
                split(descHiEnd, segA, segB,
                      ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
                r = clipCollDirectTraverseBspU16(out, segA, descHiEnd, desc, child(hi), params);
            } else {
                r = clipCollDirectTraverseBspU16(out, segA, segB, desc, child(hi), params);
            }
        }
        if (r != 0)
            return 1;
        const float q = ::vu0::ps2_fmul(plane, scale);
        const bool aLo = a <= q, bLo = b <= q;
        r = 0;
        if (aLo || bLo) {
            if (loLeaf) {
                r = clipCollDirectTestLeafU16(out, segA, segB, desc, lo, params);
            } else if (!aLo) {
                split(descLoStart, segA, segB,
                      ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(q, b), ::vu0::ps2_fsub(a, b)), 0.0f));
                r = clipCollDirectTraverseBspU16(out, descLoStart, segB, desc, child(lo), params);
            } else if (!bLo) {
                split(descLoEnd, segB, segA,
                      ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(q, a), ::vu0::ps2_fsub(b, a)), 0.0f));
                r = clipCollDirectTraverseBspU16(out, segA, descLoEnd, desc, child(lo), params);
            } else {
                r = clipCollDirectTraverseBspU16(out, segA, segB, desc, child(lo), params);
            }
        }
        return r != 0 ? 1 : 0;
    }

    // segA below segB on the axis: the lo child first.
    const float p = ::vu0::ps2_fmul(plane, scale);
    const bool aLo = a <= p, bLo = b <= p;
    int32_t r = 0;
    if (aLo || bLo) {
        if (loLeaf) {
            r = clipCollDirectTestLeafU16(out, segA, segB, desc, lo, params);
        } else if (!aLo) {
            split(ascLoStart, segA, segB,
                  ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
            r = clipCollDirectTraverseBspU16(out, ascLoStart, segB, desc, child(lo), params);
        } else if (!bLo) {
            split(ascLoEnd, segB, segA,
                  ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
            r = clipCollDirectTraverseBspU16(out, segA, ascLoEnd, desc, child(lo), params);
        } else {
            r = clipCollDirectTraverseBspU16(out, segA, segB, desc, child(lo), params);
        }
    }
    if (r != 0)
        return 1;
    const float q = ::vu0::ps2_fmul(plane, scale);
    const bool aHi = q <= a, bHi = q <= b;
    r = 0;
    if (aHi || bHi) {
        if (hiLeaf) {
            r = clipCollDirectTestLeafU16(out, segA, segB, desc, hi, params);
        } else if (!aHi) {
            split(ascHiStart, segB, segA,
                  ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(q, a), ::vu0::ps2_fsub(b, a)), 0.0f));
            r = clipCollDirectTraverseBspU16(out, ascHiStart, segB, desc, child(hi), params);
        } else if (!bHi) {
            split(ascHiEnd, segA, segB,
                  ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(q, b), ::vu0::ps2_fsub(a, b)), 0.0f));
            r = clipCollDirectTraverseBspU16(out, segA, ascHiEnd, desc, child(hi), params);
        } else {
            r = clipCollDirectTraverseBspU16(out, segA, segB, desc, child(hi), params);
        }
    }
    return r != 0 ? 1 : 0;
}
