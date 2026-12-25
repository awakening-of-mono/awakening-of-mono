#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include "ai_util_vector_decls.h"

#include <cstdint>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/kernel_decls.h"

namespace gamecore {

// Exact port of AI_UpdateVelocityXYZ (PREVIEW GAMECORE 0x40189980)
// UPGRADED: mods -- AI_UpdateVelocityXYZ is hookable
inline void AI_UpdateVelocityXYZ(float* current, const float* target, const float* rate) {
    AOM_MOD_HOOK(AI_UpdateVelocityXYZ, current, target, rate);
    // gcGlobalVar+0x190 == 0x40209190 (reloc-named above); read directly as the binary does.
    const float delta = gcGlobal()->animeDelta;

    for (int i = 0; i < 3; ++i) {
        const float goal = target[i];
        float value = current[i];
        const float step = rate[i] * delta;
        bool overshoot;
        if (value < goal) {
            value = value + step;
            overshoot = (goal < value);  // c.olt.s f2,f1
        } else {
            value = value - step;
            overshoot = (value < goal);  // c.olt.s f1,f2
        }
        if (overshoot) {
            value = goal;  // mov.s f1,f2 in the bc1tl delay slot
        }
        current[i] = value;
    }
}

// Exact port of AI_CalcIntersectionCircleXZ (PREVIEW GAMECORE 0x40189BD8)
// UPGRADED: mods -- AI_CalcIntersectionCircleXZ is hookable
// UNRECOVERABLE: the SOURCE ORDER of the two float parameters relative to the four pointer
//   parameters.  PS2 EABI draws GPR (a0..a3, t0..t3) and FP ($f12..$f19) argument registers
//   from INDEPENDENT pools, so `f(v*,v*,v*,v*,float,float)`, `f(v*,float,v*,float,v*,v*)`
//   and every other interleaving compile to byte-identical PS2 code -- the register
//   assignment here (a0,a1,a2,a3 / f12,f13) cannot distinguish them.  The pools are NOT
//   independent on the x64 host, so the choice DOES change generated code and every call
//   site must agree with it.
//   CHOICE (a choice, not a derivation): all four pointers first, then the two radii, in
//   register order.  Tie-breaker: there is currently no call site anywhere in src/ to keep
//   consistent (grep for the name finds only the ai_util_decls.h comment), and the
//   pointer-then-float grouping matches the (out, out, in, in) shape the body itself uses.
//   A caller recovered later must be CHECKED against this, not assumed to agree.
//
// Instruction landmarks:
//   40189c10..40189c38  d = |A - B| via vsqrt into Q, read back with `cfc2 v0,vc22`
//   40189c44..40189c90  the two degenerate tests.  r1+r2 == d, and |r1-r2| == d built with
//                       max(r1,r2) then one `sub` chosen by a `bc1fl` whose delay slot
//                       (`sub.s f0,f0,f20`) is NULLIFIED on the fall-through arm.
//   40189c94..40189d08  TANGENT: out1 = A + normalize(B-A) * r1, out1.w = 1, return 1.
//   40189d10..40189d5c  separation window test; both failures return 0 (`daddu v0,zero,zero`
//                       sits in the branch delay slots and runs unconditionally).
//   40189d60..40189d94  unit direction u = (B - A) / d, built into sp+0x30.
//   40189d9c..40189db0  jal GetDifferencialQuaternionWithNoRegularize (KERNEL 0x4000FEC8,
//                       sect=0 runtime import) with a0 = sp+0x10, a1 = 'XUnitVector',
//                       a2 = sp+0x30, a3 = 'YUnitVector'.
//                       !! a1/a3 decode as 0x40033050 / 0x40033060, which are the +0x10
//                       STALE DATA-import figures; the reloc NAMES are authoritative, so
//                       they are XUnitVector (TRUE 0x40033040 = (1,0,0,0)) and YUnitVector
//                       (TRUE 0x40033050 = (0,1,0,0)) -- inlined by value below.
//   40189db4..40189dc4  quaternion conjugate: `vsubbc.x.w vf5,vf0,vf0` makes vf5.x = -1 and
//                       `vmulbc.xyz.x` negates xyz, w preserved -> sp+0x20.
//   40189dc8..40189e0c  a = (r1^2 - r2^2 + d^2) / (2d); h = sqrt(r1^2 - a^2).  Local-frame
//                       hits are (a, 0, +/-h, 1) -- the y lane is the 0 left by the pre-fill.
//   40189e10..40189f00  the standard vopmula/vmadd/vmr32/vmove basis expansion of the
//                       conjugate quaternion, applied to each local hit (two identical
//                       copies in the binary, one per output).
//   40189f04..40189f34  translate both hits by A, force w = 1, return 2.
inline std::int32_t AI_CalcIntersectionCircleXZ(float* out1, float* out2, const float* centreA, const float* centreB,
                                                float radiusA, float radiusB) {
    AOM_MOD_HOOK(AI_CalcIntersectionCircleXZ, out1, out2, centreA, centreB, radiusA, radiusB);
    using namespace vu0;

    const float f20 = radiusA;  // f12 -> f20 (0x40189c00 mov.s f20,f12)
    const float f21 = radiusB;  // f13 -> f21 (0x40189bf8 mov.s f21,f13)

    // 0x40189c10..0x40189c38: d = |A - B| (3-D, see the note above).
    float centreDist;
    {
        vec4f vf5 = load(centreA);
        vec4f vf6 = load(centreB);
        const vec4f vf7 = vsub(vf5, vf6);    // vsub.xyzw
        centreDist = vsqrt(dot3(vf7, vf7));  // vmul.xyz, vmulabc.w dot; 0x40189c2c vsqrt Q,vf7w
    }

    // 0x40189c3c/0x40189c40: both outputs pre-filled with vf0 = (0,0,0,1).
    store(out1, VF00);
    store(out2, VF00);

    const float sumR = f20 + f21;  // add.s f1,f20,f21
    // |r1 - r2| built as max(r1,r2) minus the other one (0x40189c54..0x40189c88).
    const float difR = (f21 < f20) ? (f20 - f21) : (f21 - f20);

    if (sumR == centreDist || difR == centreDist) {
        // ---- TANGENT (0x40189c94) -------------------------------------------------
        vec4f vf5 = load(centreB);
        vec4f vf6 = load(centreA);
        vf5 = vmove_xyz(vf5, vsub(vf5, vf6));  // vsub.xyz
        alignas(16) float tangentOffset[4];
        store(tangentOffset, vf5);

        const vec4f vf7 = load(tangentOffset);
        const float len = vsqrt(dot3(vf7, vf7));   // 0x40189cb8 vsqrt Q,vf7w
        const float k = ::vu0::ps2_div(f20, len);  // div.s f0,f20,f0

        vf5 = load(tangentOffset);
        vf5 = vmulbc_x(vf5, vec4f{k, 0.0f, 0.0f, 0.0f});  // vmulbc.xyzw.x
        store(tangentOffset, vf5);

        vf5 = load(centreA);
        vf6 = load(tangentOffset);
        vf5 = vadd_xyz(vf5, vf6);  // vadd.xyz
        store(out1, vf5);
        out1[3] = 1.0f;  // lui at,0x3f80
        return 1;
    }

    // 0x40189d10 / 0x40189d3c: the two circles must actually overlap.
    if (!(centreDist < sumR)) {
        return 0;
    }
    if (!(difR < centreDist)) {
        return 0;
    }

    // 0x40189d60..0x40189d94: u = (B - A) / d, in the sp+0x30 quad.
    alignas(16) float unitAB[4];
    {
        vec4f vf5 = load(centreB);
        vec4f vf6 = load(centreA);
        vf5 = vmove_xyz(vf5, vsub(vf5, vf6));  // vsub.xyz
        store(unitAB, vf5);
        const float inv = ::vu0::ps2_div(1.0f, centreDist);  // div.s f0,1.0,f22
        vf5 = load(unitAB);
        vf5 = vmulbc_x(vf5, vec4f{inv, 0.0f, 0.0f, 0.0f});  // vmulbc.xyzw.x
        store(unitAB, vf5);
    }

    // 0x40189d9c..0x40189db0.  XUnitVector / YUnitVector inlined by NAME (their decoded
    // import operands are +0x10 stale -- see the banner).
    alignas(16) float diffQuat[4];
    {
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, ::XUnitVector, unitAB, ::YUnitVector);
    }

    // 0x40189db4..0x40189dc4: conjugate the quaternion into the sp+0x20 quad.
    alignas(16) float conjQuat[4];
    {
        vec4f vf11 = load(diffQuat);
        const vec4f vf5 = vsubbc_w(VF00, VF00);  // vf5.x = 0 - 1 = -1
        vf11 = vmulbc_xyz_x(vf11, vf5);          // negate xyz, keep w
        store(conjQuat, vf11);
    }

    // 0x40189dc8..0x40189e0c: the chord split and half-chord.
    const float rAsq = f20 * f20;
    const float rBsq = f21 * f21;
    const float dsq = centreDist * centreDist;
    const float twoD = centreDist + centreDist;
    const float a = ::vu0::ps2_div(((rAsq - rBsq) + dsq), twoD);
    out1[0] = a;
    out2[0] = a;
    // The binary RELOADS out1[0] here (`lwc1 f0,0(s1)`) before squaring it.
    const float aBack = out1[0];
    // `sqrt.s` on the EE FPU; the |r1-r2| < d < r1+r2 window just proved the radicand
    // positive, so no clamp is reachable.
    const float h = ::vu0::ps2_sqrt(rAsq - aBack * aBack);  // sub.s f2,f2,f0 / sqrt.s
    out1[2] = h;
    out2[2] = -h;  // neg.s f0,f2

    // 0x40189e10..0x40189f00: build the basis from the conjugate quaternion and apply it to
    // each local hit.  Two byte-identical copies in the binary, one per output.
    for (int which = 0; which < 2; ++which) {
        float* const dst = (which == 0) ? out1 : out2;
        vec4f vf8 = load(dst);  // (a, 0, +/-h, 1)
        const vec4f vf0c = VF00;
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // vaddbc.xyz.w
        vec4f vf11 = load(conjQuat);

        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // vmr32.w vf14,vf0 -> .w = 0
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // vmr32.w vf15,vf0
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // vmr32.w vf16,vf0

        vec4f acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // vmadd.xyz vf11,vf0,vf0
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf10,vf11,vf12

        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // vmul.xyz vf13,vf11,vf10

        acc = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmaddbc.xyz.w vf15,vf10,vf11
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // vmsubbc.xyz.w vf16,vf10,vf11

        acc = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf17,vf13,vf12

        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmadd.xyz vf15,vf0,vf0

        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // vsub.xyz vf14,vf12,vf17

        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        acc = vmulabc_x(vf14, vf8);
        acc = vmaddabc_y(acc, vf15, vf8);
        acc = vmaddabc_z(acc, vf16, vf8);
        vf10 = vmaddbc_w(acc, VF00, vf8);
        store(dst, vf10);
    }

    // 0x40189f04..0x40189f34: translate both hits by A, then force w = 1.
    {
        vec4f vf5 = load(out1);
        vec4f vf6 = load(centreA);
        vf5 = vadd_xyz(vf5, vf6);
        store(out1, vf5);
        vf5 = load(out2);
        vf6 = load(centreA);
        vf5 = vadd_xyz(vf5, vf6);
        store(out2, vf5);
    }
    out1[3] = 1.0f;
    out2[3] = 1.0f;
    return 2;
}

}  // namespace gamecore
