#pragma once

#include <cstdint>

#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f, load
#include "../../kernel/memory/ps2_memory.h"
#include "collision_db_header_struct.h"

extern "C" int32_t clipCollDirectTestLeafU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                               uint8_t* params);
extern "C" int32_t clipCollDirectTraverseBspU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc, uint8_t* node,
                                                  uint8_t* params);

// Exact port of clipCollDirectVisitLoBspU8U24 (RETAIL MANAGER 0x402B3640), unnamed FUN_402b3640
// Name invented: not in the binary
// UPGRADED: mods -- clipCollDirectVisitLoBspU8U24 is hookable
// The lo child of a U8U24 node, entered when either end is at or below the plane.
extern "C" inline int32_t clipCollDirectVisitLoBspU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc,
                                                        uint8_t* node, uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectVisitLoBspU8U24, out, segA, segB, desc, node, params);
    using namespace ::vu0;
    // dst = x*t + y*(1-t) on xyz, dst.w = x.w (qmtc2 vf7 / vsubbc.w.x vf8 / vmulabc / vmaddbc.xyz.w).
    const auto split = [](float* dst, const float* x, const float* y, float t) {
        store(dst, vmove_xyz(load(x), vmaddbc_w(vmulabc_x(load(x), qmtc2(t)), load(y), vsubbc_x(VF00, qmtc2(t)))));
    };
    // node: +0 plane; +4 word = axis (bits 0-1) | lo index (2-15) | lo-leaf (16) | hi index (17-30) | hi-leaf (31).
    const uint32_t word = reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->packed;
    const int32_t axis = static_cast<int32_t>(word & 3u);
    const float scale = reinterpret_cast<const ::gamecore::player_clipcolldirect_re::ccd_paramBlk*>(params)->scale;
    const float p = ::vu0::ps2_fmul(reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->split, scale);
    const float a = segA[axis];
    const float b = segB[axis];
    const bool aLo = a <= p, bLo = b <= p;
    if (!aLo && !bLo)
        return 0;
    const int32_t lo =
        static_cast<int32_t>((word >> ::manager::kCollisionNodeLoShift) & ::manager::kCollisionNodeChildMask);
    if (((word >> ::manager::kCollisionNodeLoLeafShift) & 1u) != 0)
        return clipCollDirectTestLeafU8U24(out, segA, segB, desc, lo, params);
    uint8_t* const child = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->nodes + lo * 8));
    float clipEnd[4], clipStart[4];
    if (!aLo) {
        split(clipStart, segA, segB,
              ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
        return clipCollDirectTraverseBspU8U24(out, clipStart, segB, desc, child, params);
    }
    if (!bLo) {
        split(clipEnd, segB, segA, ::vu0::ps2_fadd(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
        return clipCollDirectTraverseBspU8U24(out, segA, clipEnd, desc, child, params);
    }
    return clipCollDirectTraverseBspU8U24(out, segA, segB, desc, child, params);
}

// Exact port of clipCollDirectVisitHiBspU8U24 (RETAIL MANAGER 0x402B37B8), unnamed FUN_402b37b8
// Name invented: not in the binary
// UPGRADED: mods -- clipCollDirectVisitHiBspU8U24 is hookable
// The hi child of a U8U24 node, entered when either end is at or above the plane.
extern "C" inline int32_t clipCollDirectVisitHiBspU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc,
                                                        uint8_t* node, uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectVisitHiBspU8U24, out, segA, segB, desc, node, params);
    using namespace ::vu0;
    const auto split = [](float* dst, const float* x, const float* y, float t) {
        store(dst, vmove_xyz(load(x), vmaddbc_w(vmulabc_x(load(x), qmtc2(t)), load(y), vsubbc_x(VF00, qmtc2(t)))));
    };
    const uint32_t word = reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->packed;
    const int32_t axis = static_cast<int32_t>(word & 3u);
    const float scale = reinterpret_cast<const ::gamecore::player_clipcolldirect_re::ccd_paramBlk*>(params)->scale;
    const float p = ::vu0::ps2_fmul(reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->split, scale);
    const float a = segA[axis];
    const float b = segB[axis];
    const bool aHi = p <= a, bHi = p <= b;
    if (!aHi && !bHi)
        return 0;
    const int32_t hi =
        static_cast<int32_t>((word >> ::manager::kCollisionNodeHiShift) & ::manager::kCollisionNodeChildMask);
    if (static_cast<int32_t>(word) < 0)
        return clipCollDirectTestLeafU8U24(out, segA, segB, desc, hi, params);
    uint8_t* const child = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->nodes + hi * 8));
    float clipEnd[4], clipStart[4];
    if (!aHi) {
        split(clipStart, segB, segA,
              ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, a), ::vu0::ps2_fsub(b, a)), 0.0f));
        return clipCollDirectTraverseBspU8U24(out, clipStart, segB, desc, child, params);
    }
    if (!bHi) {
        split(clipEnd, segA, segB, ::vu0::ps2_fsub(::vu0::ps2_div(::vu0::ps2_fsub(p, b), ::vu0::ps2_fsub(a, b)), 0.0f));
        return clipCollDirectTraverseBspU8U24(out, segA, clipEnd, desc, child, params);
    }
    return clipCollDirectTraverseBspU8U24(out, segA, segB, desc, child, params);
}

// Exact port of clipCollDirectTraverseBspU8U24 (RETAIL MANAGER 0x402B8E28), unnamed FUN_402b8e28
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A6B40 -- dispatches to the two child visitors; order test <=
// UPGRADED: mods -- clipCollDirectTraverseBspU8U24 is hookable
extern "C" inline int32_t clipCollDirectTraverseBspU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc,
                                                         uint8_t* node, uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTraverseBspU8U24, out, segA, segB, desc, node, params);
    const int32_t axis =
        static_cast<int32_t>(reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->packed & 3u);
    int32_t r;
    if (segB[axis] <= segA[axis]) {
        r = clipCollDirectVisitHiBspU8U24(out, segA, segB, desc, node, params);
        if (r == 0)
            r = clipCollDirectVisitLoBspU8U24(out, segA, segB, desc, node, params);
    } else {
        r = clipCollDirectVisitLoBspU8U24(out, segA, segB, desc, node, params);
        if (r == 0)
            r = clipCollDirectVisitHiBspU8U24(out, segA, segB, desc, node, params);
    }
    return r != 0 ? 1 : 0;
}
