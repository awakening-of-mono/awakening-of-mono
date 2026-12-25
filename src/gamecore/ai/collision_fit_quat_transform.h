#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cmath>
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "accel_curve_work_struct.h"

namespace gamecore {
inline void AI_GetYRotQuaternion(float* outQuat, const float* dir);      // 0x4018AE70
inline float AI_GetTimeFromAccelC3(float a, float b, float c, float d);  // 0x4018B688
}

// Exact port of transformQuatForCollisionFit (RETAIL GAMECORE 0x401A0EF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40191980 -- kite work +0x280/+0x4190/+0x4210 are +0x2E0/+0x600/+0x680
// UPGRADED: mods -- transformQuatForCollisionFit is hookable
inline void transformQuatForCollisionFit(::gamecore::KiteWork* kiteWork, uint32_t* aiParamBlock, uint8_t* accelCurve) {
    AOM_MOD_HOOK(transformQuatForCollisionFit, kiteWork, aiParamBlock, accelCurve);
    using namespace vu0;

    ::gamecore::AccelCurveWork* const curve = reinterpret_cast<::gamecore::AccelCurveWork*>(accelCurve);
    const ::gamecore::SmallAnimalAIParam* const aiParam =
        reinterpret_cast<const ::gamecore::SmallAnimalAIParam*>(aiParamBlock);
    uint8_t* startVel = reinterpret_cast<uint8_t*>(curve->startVel);
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    alignas(16) float quatBuf[4];
    ::gamecore::AI_GetYRotQuaternion(
        quatBuf, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(objData->quatPtr.addr)));

    // ---- 0x401919d8..0x40191a4c: quaternion -> rotation matrix, then rotate vf8 ----
    store(startVel, quat_matrix_mul(load(quatBuf), load(kiteWork->velocity)));

    // ---- 0x40191a50..0x40191b38: seed the ray at accelCurve+0x40, normalize, scale ----
    uint8_t* startAccel = reinterpret_cast<uint8_t*>(curve->startAccel);
    store(startAccel, load(aiParam->dir));  // 7a220020 lq v0,32(s1) / 7e820040 sq
    curve->startAccel[1] = 0.0f;            // ae800044 sw zero,68(s4) — the .y lane

    volatile float vw;  // models 4a0003bf vwaitq
    vec4f sq;           // vf7 throughout: the squared-component scratch

    vec4f accelVec = load(startAccel);  // da650000 lqc2 vf5,0(s3)
    sq.w = ::vu0::dot3(accelVec, accelVec);
    vw = sq.w;
    float qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
    accelVec = ::vu0::vmove_xyz(accelVec, ::vu0::vmulq(accelVec, qr));
    store(startAccel, accelVec);  // fa650000 sqc2 vf5,0(s3)

    vec4f v280 = load(kiteWork->velocity);
    sq.w = ::vu0::dot3(v280, v280);
    vw = sq.w;
    float velocityLen = ::vu0::vsqrt(sq.w);  // 4ba703bd vsqrt Q,vf7w + cfc2/mtc1

    alignas(16) uint8_t diffBuf[16];  // the PS2 frame's sp+16
    store(diffBuf, vsub(load(kiteWork->curPathPoint.pos), load(kiteWork->prevPathPoint.pos)));
    vec4f dV = load(diffBuf);  // d8650000 lqc2 vf5,0(v1)
    sq.w = ::vu0::dot3(dV, dV);
    vw = sq.w;
    qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
    dV = ::vu0::vmove_xyz(dV, ::vu0::vmulq(dV, qr));
    store(diffBuf, dV);  // f8650000 sqc2 vf5,0(v1)

    // 0x40191ae8 `sqc2 vf5,0(v1)` parks the normalized difference at sp+16, and the delay slot
    // 0x40191af0 `lwc1 f12,20(sp)` feeds sp+20 — its .y lane — to the call.  The old code passed
    // diffBuf[4] and diffBuf[0], i.e. two uint8_t BYTES of the buffer, to a two-argument spelling.
    float atanVal = ::kernel::iosGetASinfExact(dV.y);
    float scale = velocityLen + ((-atanVal * kiteWork->goalAIParam.dist) / 15.707962f + 1.0f);
    accelVec = load(startAccel);  // da650000 lqc2 vf5,0(s3)
    accelVec = vmulbc_x(accelVec, qmtc2(scale));
    store(startAccel, accelVec);  // fa650000 sqc2 vf5,0(s3)

    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint32_t* posData = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(objData->posPtr.addr));
    store(curve->startPos, load(posData));
    store(curve->endPos, load(aiParam->pos));

    store(curve->endVel, load(::ZeroVector));
    curve->scalarTarget = 0.0f;  // 40191b70 sw zero,148(s4)

    float scalarTarget = curve->scalarTarget;  // 40191b78 lwc1 f15,148(s4)
    float dirDot = aiParam->dirDot;            // 40191b7c lwc1 f0,76(s1)
    float dist;

    if (scalarTarget < dirDot) {       // 40191b80 c.olt.s / 40191b84 bc1f
        alignas(16) uint8_t dirB[16];  // the PS2 frame's sp+64
        // 40191b8c/90 lqc2 vf5,0(accelCurve+0x60) ; lqc2 vf6,0(accelCurve+0x50)
        store(dirB, vsub(load(curve->endPos), load(curve->startPos)));  // 4be629ec vsub.xyzw
        vec4f pV = load(dirB);
        sq.w = ::vu0::dot3(pV, pV);
        vw = sq.w;
        dist = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f14

        pV = load(dirB);  // d8a50000 lqc2 vf5,0(a1)
        sq.w = ::vu0::dot3(pV, pV);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        pV = ::vu0::vmove_xyz(pV, ::vu0::vmulq(pV, qr));
        store(dirB, pV);  // f8a50000 sqc2 vf5,0(a1)

        vec4f velDir = load(startVel);  // daa50000 lqc2 vf5,0(s5)
        sq.w = ::vu0::dot3(velDir, velDir);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        velDir = ::vu0::vmove_xyz(velDir, ::vu0::vmulq(velDir, qr));

        vec4f accelDir = load(startAccel);  // da650000 lqc2 vf5,0(s3)
        sq.w = ::vu0::dot3(accelDir, accelDir);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        accelDir = ::vu0::vmove_xyz(accelDir, ::vu0::vmulq(accelDir, qr));

        vec4f velVec = load(startVel);  // daa70000 lqc2 vf7,0(s5)
        sq.w = ::vu0::dot3(velVec, velVec);
        vw = sq.w;
        float startVelLen = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f12

        vec4f dirV = load(dirB);
        float dot1 = ::vu0::dot3(velDir, dirV);
        float velTerm = startVelLen * dot1;  // 40191c7c mul.s f12,f12,f0

        vec4f accelVecB = load(startAccel);  // da670000 lqc2 vf7,0(s3)
        sq.w = ::vu0::dot3(accelVecB, accelVecB);
        vw = sq.w;
        float startAccelLen = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f1
        float dot2 = ::vu0::dot3(accelDir, dirV);  // -> f13

        curve->curveTime = ::gamecore::AI_GetTimeFromAccelC3(velTerm, startAccelLen * dot2, dist, curve->scalarTarget);
    } else {                                                            // 0x40191cd0
        alignas(16) uint8_t dirB[16];                                   // the PS2 frame's sp+112
        store(dirB, vsub(load(curve->endPos), load(curve->startPos)));  // 4be629ec vsub.xyzw
        vec4f pV = load(dirB);
        sq.w = ::vu0::dot3(pV, pV);
        vw = sq.w;
        dist = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f14

        pV = load(dirB);  // d8c50000 lqc2 vf5,0(a2)
        sq.w = ::vu0::dot3(pV, pV);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        pV = ::vu0::vmove_xyz(pV, ::vu0::vmulq(pV, qr));
        store(dirB, pV);  // f8c50000 sqc2 vf5,0(a2)

        vec4f velDir = load(startVel);  // daa50000 lqc2 vf5,0(s5)
        sq.w = ::vu0::dot3(velDir, velDir);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        velDir = ::vu0::vmove_xyz(velDir, ::vu0::vmulq(velDir, qr));

        vec4f accelDir = load(startAccel);  // da650000 lqc2 vf5,0(s3)
        sq.w = ::vu0::dot3(accelDir, accelDir);
        vw = sq.w;
        qr = ::vu0::vrsqrt(::vu0::VF00.w, sq.w);
        accelDir = ::vu0::vmove_xyz(accelDir, ::vu0::vmulq(accelDir, qr));

        vec4f velVec = load(startVel);  // daa70000 lqc2 vf7,0(s5)
        sq.w = ::vu0::dot3(velVec, velVec);
        vw = sq.w;
        float startVelLen = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f12

        vec4f dirV = load(dirB);
        float dot1 = ::vu0::dot3(velDir, dirV);
        float velTerm = startVelLen * dot1;  // 40191dc0 mul.s f12,f12,f0

        vec4f accelVecB = load(startAccel);  // da670000 lqc2 vf7,0(s3)
        sq.w = ::vu0::dot3(accelVecB, accelVecB);
        vw = sq.w;
        float startAccelLen = ::vu0::vsqrt(sq.w);  // 4ba703bd -> f1
        float dot2 = ::vu0::dot3(accelDir, dirV);  // -> f13

        // 0x40191e0c `lui at,0x4120` + 0x40191e10 `mtc1 at,f15` = 10.0f on this path only.
        curve->curveTime = ::gamecore::AI_GetTimeFromAccelC3(velTerm, startAccelLen * dot2, dist, 10.0f);
    }
}
