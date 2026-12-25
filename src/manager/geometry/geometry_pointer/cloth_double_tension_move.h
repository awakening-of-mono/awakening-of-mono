#include "../layout_class_struct.h"
// Exact port of DispCloth (PREVIEW MANAGER 0x402B2DF0):

// Exact port of FlushClothWork (RETAIL MANAGER 0x402C0530)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B2EB0 -- layout class: cloth def table +0x184 -> +0x180; cloth chain mesh object +0x20 -> +0x24
// UPGRADED: mods -- FlushClothWork is hookable
inline void FlushClothWork(int32_t layoutObj) {
    AOM_MOD_HOOK(FlushClothWork, layoutObj);
    ::manager::LayoutClass* lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)));
    int16_t* clothDef = ::kernel::ps2mem::ps2ptr<int16_t>(static_cast<std::uint32_t>(lc->clothDefs.addr));
    int32_t chainBase = static_cast<int32_t>(lc->clothWork->chains.addr);

    int32_t chainCount = 0;
    if (*clothDef >= 0) {
        int16_t* scan = clothDef;
        do {
            scan += 0x1A;
            ++chainCount;
        } while (*scan >= 0);
    }
    if (chainCount <= 0)
        return;

    for (int32_t i = 0; i < chainCount; ++i) {
        int32_t group = chainBase + 8;
        if (*clothDef == 1) {
            int32_t node = ::kernel::isysGroupForFirst(group);
            int32_t obj = 0;
            if (node != 0) {
                obj = node;  // 40102f74 lw s1,0(s0): folded into the host iterator
                for (;;) {
                    ::kernel::isysRequestDeleteObj(obj);
                    node = ::kernel::isysGroupForNext(node);
                    if (node == 0)
                        break;  // bnel 0x40102F90 nullifies its `lw s1,0(s0)`
                    obj = node;
                }
            }
            // NOT a stale-variable bug: the nullified delay slot leaves s1 holding the LAST
            // walked object, and 0x40102FA4 passes that, not the iterator.
            if (obj != 0)
                ::kernel::isysGroupForExit(obj);
            ::kernel::isysDeleteGroupAllObj(group);
        } else {
            meshObjectFree(
                ::kernel::ps2mem::ps2ptr<::manager::ClothChain>(static_cast<uint32_t>(chainBase))->meshObject);
        }
        clothDef += 0x1A;
        chainBase += 0x90;
    }
}

// Exact port of clothmath_doubleTensionMove (PREVIEW MANAGER 0x402B36B8):
// UPGRADED: mods -- clothmath_doubleTensionMove is hookable
inline void clothmath_doubleTensionMove(float* pos1, const float* pos2, const float* anchor, float thresholdSq,
                                        float strength, float minDist) {
    AOM_MOD_HOOK(clothmath_doubleTensionMove, pos1, pos2, anchor, thresholdSq, strength, minDist);
    using namespace vu0;
    const vec4f a = load(anchor);

    // sp+0x00: pos1 pulled to within 1/minDist of the anchor.
    vec4f cur = load(pos1);
    vec4f d = vsub(cur, a);  // vsub.xyzw vf8
    vec4f sq = vmul(d, d);   // vmul.xyz; .w is not read
    sq.x = vaddbc_y(sq, sq).x;
    sq.x = vaddbc_z(sq, sq).x;
    float q = vrsqrt(VF00.w, sq.x);
    if (q < minDist)  // cfc2 vc22; c.olt.s @0x402b36f0
        cur = vadd_xyz(a, vmulbc_xyz_x(d, qmtc2(ps2_fmul(strength, q))));

    const vec4f p2 = load(pos2);
    const vec4f d2 = vmove_xyz(p2, vsub(p2, cur));  // vsub.xyz
    sq = vmul(d2, d2);
    sq.x = vaddbc_y(sq, sq).x;
    sq.x = vaddbc_z(sq, sq).x;
    // bc1f @0x402b375c: at or under the threshold, pos1 takes sp+0x00 and the third pass is skipped.
    if (thresholdSq < sq.x) {
        const float len = ps2_sqrt(sq.x);
        const float k = ps2_fsub(1.0f, ps2_div(ps2_fsub(len, strength), len));
        cur = vadd_xyz(cur, vmulbc_x(d2, qmtc2(ps2_fsub(1.0f, ps2_fmul(k, k)))));  // vmulbc.xyzw.x

        d = vsub(cur, a);
        sq = vmul(d, d);
        sq.x = vaddbc_y(sq, sq).x;
        sq.x = vaddbc_z(sq, sq).x;
        q = vrsqrt(VF00.w, sq.x);
        if (q < minDist)  // c.olt.s @0x402b37e8
            cur = vadd_xyz(a, vmulbc_xyz_x(d, qmtc2(ps2_fmul(strength, q))));
    }
    store(pos1, cur);  // sq v0,0(a0) @0x402b3818
}
