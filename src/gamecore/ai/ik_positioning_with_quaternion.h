#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "animal_ai_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "accel_curve_work_struct.h"

inline int AI_CheckInAnimalLayout(const float* layout, const float* pos);  // ai/ai_util/animal_ai_setup.h, global scope

namespace gamecore {
inline int AI_CheckNormZero(const float* v);                           // ai/ai_util/ai_geometry_queries.h
inline int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b);  // ai/kite_ai.h

// Exact port of Kite_JudgeEnterNearPlayer (RETAIL GAMECORE 0x401A0678)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeEnterNearPlayer is hookable
inline std::int32_t Kite_JudgeEnterNearPlayer(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_JudgeEnterNearPlayer, work);
    using namespace vu0;
    if (work->isLeader == 0)
        return 0;
    if (static_cast<std::uint32_t>(work->mode - 12) < 3)
        return 0;
    const float* const goal = &work->layout810.pos[0];
    if (Kite_CmpPathPoint(reinterpret_cast<const int32_t*>(&work->curPathPoint),
                          reinterpret_cast<const int32_t*>(&work->pendingPathPoint)) == 0) {
        const float* const anchor = &work->kitePathWork.specialLayout.pos[0];
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        const float* const pos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layout->posPtr.addr));
        const auto distXZ2 = [](const float* a, const float* b) {
            vec4f d = vsub(load(a), load(b));
            d = vmul(d, d);
            return vaddbc_z(d, d).x;
        };
        const float selfToAnchor = distXZ2(pos, anchor);
        const float goalToAnchor = distXZ2(goal, anchor);
        const float selfToGoal = vsqrt(distXZ2(pos, goal));
        bool leave = true;
        if (::AI_CheckInAnimalLayout(goal, &work->playerAIParam.pos[0]) != 0) {
            if (::AI_CheckInAnimalLayout(anchor, pos) != 0)
                leave = false;
            else if (!(goalToAnchor < selfToAnchor))
                leave = 100.0f < work->layout810.radius - selfToGoal;
        }
        if (!leave)
            return 1;
    }
    if (!(8.0f < work->playerSpeed))
        return 0;
    return ::AI_CheckInAnimalLayout(goal, &work->playerAIParam.pos[0]) != 0 ? 1 : 0;
}

// Exact port of Kite_GetPathSegmentGoal (RETAIL GAMECORE 0x401A0800)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_GetPathSegmentGoal is hookable
inline void Kite_GetPathSegmentGoal(::gamecore::KiteWork* work, float* out, const float* target, float lift) {
    AOM_MOD_HOOK(Kite_GetPathSegmentGoal, work, out, target, lift);
    using namespace vu0;
    const float* const base = &work->prevPathPoint.pos[0];
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    const float* const head = &work->curPathPoint.pos[0];
    const vec4f h = load(head);
    alignas(16) float dir[4];  // sp+16
    store(dir, vmove_xyz(h, vsub(h, load(base))));
    const vec4f p = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr)));
    alignas(16) float rel[4];  // sp+0
    store(rel, vmove_xyz(p, vsub(p, load(base))));
    if (AI_CheckNormZero(dir) == 0) {
        store(out, vadd_xyz(h, load(target)));
        return;
    }

    alignas(16) float unit[4];  // sp+32
    store(unit, normalize3(load(dir)));
    alignas(16) float q[4];  // sp+64
    ::kernel::GetDifferencialQuaternionWithNoRegularize(q, ::ZUnitVector, unit, ::YUnitVector);
    const vec4f qv = load(q);
    const vec4f inv = vmulbc_xyz_x(qv, vsubbc_w(VF00, VF00));  // vsubbc.x.w: -1 in .x
    store(dir, quat_matrix_mul(qv, load(dir)));
    store(rel, quat_matrix_mul(qv, load(rel)));

    alignas(16) float res[4];  // sp+48
    std::memcpy(res, target, 16);
    if (0.0f < rel[2])
        res[2] = res[2] + (rel[2] + lift);
    else
        res[2] = res[2] + lift;
    if (dir[2] < res[2])
        res[2] = dir[2] + target[2];
    res[3] = 1.0f;
    store(out, vadd_xyz(quat_matrix_mul(inv, load(res)), load(base)));
}
}  // namespace gamecore

// Exact port of computeIKPositioningWithQuaternion (RETAIL GAMECORE 0x401A0B10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401915A0 -- kite work +0x280 is +0x2E0
// UPGRADED: mods -- computeIKPositioningWithQuaternion is hookable
inline float computeIKPositioningWithQuaternion(::gamecore::KiteWork* kiteWork, uint8_t* aiParamRaw,
                                                uint8_t* accelCurve) {
    AOM_MOD_HOOK(computeIKPositioningWithQuaternion, kiteWork, aiParamRaw, accelCurve);
    ::gamecore::SmallAnimalAIParam* const aiParam = reinterpret_cast<::gamecore::SmallAnimalAIParam*>(aiParamRaw);
    using namespace vu0;

    uint8_t* paramVel = reinterpret_cast<uint8_t*>(kiteWork->velocity);
    ::gamecore::AccelCurveWork* const curve = reinterpret_cast<::gamecore::AccelCurveWork*>(accelCurve);
    uint8_t* startVel = reinterpret_cast<uint8_t*>(curve->startVel);  // 401915e4 addiu a2,s3,48

    void* current =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));  // 401915c4
    ::manager::LayoutClass* objData = ::manager::GetLayoutClass(static_cast<uint8_t*>(current));
    ::manager::LayoutClass* s1 = objData;  // 401915cc

    // 401915e0 `lw a1,316(s1)` is a FOUR-byte load of a PS2 pointer field, and the callee
    // gets its VALUE.  The old code passed `s1 + 0x13C`, i.e. the field's ADDRESS.
    uint8_t quatBuffer[16];  // the PS2 frame's sp+0
    ::gamecore::AI_GetYRotQuaternion(
        reinterpret_cast<float*>(quatBuffer),
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(s1->quatPtr.addr)));

    // ---- 0x401915EC..0x40191660: quaternion -> rotation matrix, then rotate vf8 ----
    vec4f vf8 = load(paramVel);  // da080000 lqc2 vf8,0(s0)
    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
    vec4f vf11 = load(quatBuffer);  // d84b0000 lqc2 vf11,0(v0)

    vec4f vf14, vf15, vf16;
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;

    vec4f acc = vopmula(vf11, vf12);  // 4bcc5afe vopmula.xyz ACC,vf11,vf12
    // 4bc002e9 vmadd.xyz vf11,vf0,vf0 : vf11.xyz = ACC.xyz + vf0.xyz*vf0.xyz = ACC.xyz, the
    // component rotation (q.y, q.z, q.x).  vf11.w is NOT in the mask and still holds the
    // quaternion's w, which 4bcb53cb / 4bcb540f broadcast below.
    vf11.x = acc.x;
    vf11.y = acc.y;
    vf11.z = acc.z;
    vec4f vf10;
    vf10.x = acc.x + vf11.x * vf12.x;
    vf10.y = acc.y + vf11.y * vf12.y;
    vf10.z = acc.z + vf11.z * vf12.z;
    vf10.w = 0.0f;  // unchanged on hardware; provably dead

    vec4f vf13;  // 4bca5b6a vmul.xyz vf13,vf11,vf10
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    vf13.w = 0.0f;  // unchanged on hardware; never read

    acc = vopmula(vf11, vf10);  // 4bca5afe vopmula.xyz ACC,vf11,vf10
    vf15.x = acc.x + vf10.x * vf11.w;
    vf15.y = acc.y + vf10.y * vf11.w;
    vf15.z = acc.z + vf10.z * vf11.w;
    vf16.x = acc.x - vf10.x * vf11.w;
    vf16.y = acc.y - vf10.y * vf11.w;
    vf16.z = acc.z - vf10.z * vf11.w;

    acc = vopmula(vf13, vf12);  // 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17;                 // 4bcc6c69 vmadd.xyz vf17,vf13,vf12
    vf17.x = acc.x + vf13.x * vf12.x;
    vf17.y = acc.y + vf13.y * vf12.y;
    vf17.z = acc.z + vf13.z * vf12.z;
    vf17.w = 0.0f;  // unchanged on hardware; never read

    acc = vopmula(vf15, vf12);  // 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15.x = acc.x;
    vf15.y = acc.y;
    vf15.z = acc.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // Single-lane copies under their own masks; the order matters, so they run in sequence.
    vf17.y = vf14.y;
    vf17.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17.z;

    acc = vmulabc_x(vf14, vf8);                  // 4be871bc vmulabc.xyzw.x  ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);            // 4be878bd vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);            // 4be880be vmaddabc.xyzw.z ACC,vf16,vf8
    store(startVel, vmaddbc_w(acc, VF00, vf8));  // 4be8028b + f8ca0000 sqc2 vf10,0(a2)

    store(curve->startAccel, load(::ZeroVector));  // 40191678 lq / 40191688 sq v0,64(s3)
    // 40191694 `lw v1,308(s1)` -- a 4-byte PS2 pointer field; 40191698/9c copy the quad it
    // points at.
    store(curve->startPos, load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(s1->posPtr.addr))));
    store(curve->endPos, load(aiParam->pos));
    curve->scalarTarget = 1.0f;
    store(curve->endVel, load(::ZeroVector));

    // 40191674 `mtc1 zero,f15` sets f15 = 0.0f once; only the else arm rewrites it (10.0f at
    // 0x40191950/54), so the true arm still passes 0.0f.
    const float cmp = aiParam->dirDot;  // 401916b4 lwc1 f0,76(s2)
    float f12, f13, f14, f15;           // the four arguments of the final call

    volatile float vw;  // models 4a0003bf vwaitq
    vec4f sq;           // vf7 throughout: the squared-component scratch

    if (0.0f < cmp) {  // 401916b8 c.olt.s f15,f0 / bc bc1f
        alignas(16) uint8_t toTargetDir[16];
        // 401916c4/c8 lqc2 vf5,0(t1=accelCurve+0x60) ; lqc2 vf6,0(a1=accelCurve+0x50)
        store(toTargetDir, vsub(load(curve->endPos), load(curve->startPos)));  // 4be629ec vsub.xyzw
        vec4f d = load(toTargetDir);                                           // 401916d4 lqc2 vf7,0(a3)
        sq.x = d.x * d.x;
        sq.y = d.y * d.y;
        sq.z = d.z * d.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        f14 = vsqrt(sq.w);  // 401916e8 vsqrt Q,vf7w -> f14

        d = load(toTargetDir);  // 401916f8 lqc2 vf5,0(a3)
        sq.x = d.x * d.x;
        sq.y = d.y * d.y;
        sq.z = d.z * d.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        float q = vrsqrt(VF00.w, sq.w);  // 4019170c vrsqrt Q,vf0w,vf7w
        d.x *= q;
        d.y *= q;
        d.z *= q;               // 40191714 vmulq.xyz vf5,vf5,Q
        store(toTargetDir, d);  // 40191718 sqc2 vf5,0(a3)

        alignas(16) uint8_t sp16[16];
        vec4f r = load(startVel);  // 40191720 lqc2 vf5,0(a2)
        sq.x = r.x * r.x;
        sq.y = r.y * r.y;
        sq.z = r.z * r.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        q = vrsqrt(VF00.w, sq.w);
        r.x *= q;
        r.y *= q;
        r.z *= q;
        store(sp16, r);  // 40191740 sqc2 vf5,0(a0)

        alignas(16) uint8_t sp32[16];
        uint8_t* startAccel = reinterpret_cast<uint8_t*>(curve->startAccel);  // 40191748 addiu v1,s3,64
        vec4f z = load(startAccel);                                           // 4019174c lqc2 vf5,0(v1)
        sq.x = z.x * z.x;
        sq.y = z.y * z.y;
        sq.z = z.z * z.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        q = vrsqrt(VF00.w, sq.w);  // zero quad -> +FLT_MAX, not +inf
        z.x *= q;
        z.y *= q;
        z.z *= q;
        store(sp32, z);  // 4019176c sqc2 vf5,0(a1)

        vec4f rr = load(startVel);  // 40191770 lqc2 vf7,0(a2)
        sq.x = rr.x * rr.x;
        sq.y = rr.y * rr.y;
        sq.z = rr.z * rr.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        f12 = vsqrt(sq.w);  // 40191784 vsqrt Q,vf7w -> f12

        vec4f n16 = load(sp16), n48 = load(toTargetDir);       // 40191794/98
        f12 *= n16.x * n48.x + n16.y * n48.y + n16.z * n48.z;  // 401917b8 mul.s f12,f12,f0

        vec4f zz = load(startAccel);  // 401917bc lqc2 vf7,0(v1)
        sq.x = zz.x * zz.x;
        sq.y = zz.y * zz.y;
        sq.z = zz.z * zz.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        const float accelLen = vsqrt(sq.w);  // 401917d0 vsqrt Q,vf7w -> f1

        vec4f n32 = load(sp32);  // 401917e0 lqc2 vf5,0(a1)
        // The jal's delay slot 0x4019195C `mul.s f13,f1,f13` runs on BOTH arms.
        f13 = accelLen * (n32.x * n48.x + n32.y * n48.y + n32.z * n48.z);
        f15 = 0.0f;  // 40191674, never rewritten on this arm
    } else {         // 0x40191810
        alignas(16) uint8_t toTargetDir2[16];
        // 40191810/14 lqc2 vf5,0(t3=accelCurve+0x60) ; lqc2 vf6,0(t2=accelCurve+0x50)
        store(toTargetDir2, vsub(load(curve->endPos), load(curve->startPos)));  // 4be629ec vsub.xyzw
        vec4f d = load(toTargetDir2);                                           // 40191820 lqc2 vf7,0(t0)
        sq.x = d.x * d.x;
        sq.y = d.y * d.y;
        sq.z = d.z * d.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        f14 = vsqrt(sq.w);  // 40191834 vsqrt Q,vf7w -> f14

        d = load(toTargetDir2);  // 40191844 lqc2 vf5,0(t0)
        sq.x = d.x * d.x;
        sq.y = d.y * d.y;
        sq.z = d.z * d.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        float q = vrsqrt(VF00.w, sq.w);  // 40191858 vrsqrt Q,vf0w,vf7w
        d.x *= q;
        d.y *= q;
        d.z *= q;                // 40191860 vmulq.xyz vf5,vf5,Q
        store(toTargetDir2, d);  // 40191864 sqc2 vf5,0(t0)

        alignas(16) uint8_t sp64[16];
        vec4f r = load(startVel);  // 4019186c lqc2 vf5,0(a2)
        sq.x = r.x * r.x;
        sq.y = r.y * r.y;
        sq.z = r.z * r.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        q = vrsqrt(VF00.w, sq.w);
        r.x *= q;
        r.y *= q;
        r.z *= q;
        store(sp64, r);  // 4019188c sqc2 vf5,0(a0)

        alignas(16) uint8_t sp80[16];
        uint8_t* startAccel = reinterpret_cast<uint8_t*>(curve->startAccel);  // 40191894 addiu v1,s3,64
        vec4f z = load(startAccel);                                           // 40191898 lqc2 vf5,0(v1)
        sq.x = z.x * z.x;
        sq.y = z.y * z.y;
        sq.z = z.z * z.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        q = vrsqrt(VF00.w, sq.w);  // zero quad -> +FLT_MAX, not +inf
        z.x *= q;
        z.y *= q;
        z.z *= q;
        store(sp80, z);  // 401918b8 sqc2 vf5,0(a1)

        vec4f rr = load(startVel);  // 401918bc lqc2 vf7,0(a2)
        sq.x = rr.x * rr.x;
        sq.y = rr.y * rr.y;
        sq.z = rr.z * rr.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        f12 = vsqrt(sq.w);  // 401918d0 vsqrt Q,vf7w -> f12

        vec4f n64 = load(sp64), n96 = load(toTargetDir2);      // 401918e0/e4
        f12 *= n64.x * n96.x + n64.y * n96.y + n64.z * n96.z;  // 40191904 mul.s f12,f12,f0

        vec4f zz = load(startAccel);  // 40191908 lqc2 vf7,0(v1)
        sq.x = zz.x * zz.x;
        sq.y = zz.y * zz.y;
        sq.z = zz.z * zz.z;
        sq.w = sq.x + sq.y + sq.z;
        vw = sq.w;
        const float accelLen = vsqrt(sq.w);  // 4019191c vsqrt Q,vf7w -> f1

        vec4f n80 = load(sp80);  // 4019192c lqc2 vf5,0(a1)
        f13 = accelLen * (n80.x * n96.x + n80.y * n96.y + n80.z * n96.z);
        f15 = 10.0f;  // 40191950 lui at,0x4120 / 54 mtc1 f15
    }

    const float t = ::gamecore::AI_GetTimeFromAccelC3(f12, f13, f14, f15);
    curve->curveTime = t;
    return t;
}
