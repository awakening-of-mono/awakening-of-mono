#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../effects/death_tentacle_work_struct.h"

namespace gamecore {

// Exact port of physicsAnimInterpolate (PREVIEW GAMECORE 0x40141510), unnamed FUN_40141510
// Name invented: not in the binary
// UPGRADED: mods -- physicsAnimInterpolate is hookable
//
// UNRECOVERABLE: the GPR/FP argument interleave.  PS2 EABI draws a0/a1 and f12..f14 from
// independent pools, so this list and every interleaving of the same five values compile to
// byte-identical PS2 code.  CHOICE: the two pointers first, then f12/f13/f14 in register
// order — tie-broken on the existing declaration and its five call sites.
inline void physicsAnimInterpolate(::gamecore::DeathTentacleNodeWork* params, uint8_t* workRaw, float amplitude,
                                   float duration, float brakeAccel) {
    AOM_MOD_HOOK(physicsAnimInterpolate, params, workRaw, amplitude, duration, brakeAccel);
    ::gamecore::DeathTentacleCurve* const work = reinterpret_cast<::gamecore::DeathTentacleCurve*>(workRaw);
    using namespace vu0;

    if (work->curveTime < work->elapsedTime) {
        alignas(16) float velDir[4];
        alignas(16) float scaledDir[4];
        alignas(16) float randomOffset[4];

        store(velDir, load(work->velocity));
        velDir[0] = 0.0f;
        velDir[1] = 0.0f;

        if (AI_CheckNormZero(velDir) != 0) {
            vec4f vf5 = load(velDir);
            vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};
            float acc_w = VF00.w * vf7.x;
            acc_w += VF00.w * vf7.y;
            vf7.w = acc_w + VF00.w * vf7.z;
            const float Q = vrsqrt(VF00.w, vf7.w);
            vf5.x *= Q;
            vf5.y *= Q;
            vf5.z *= Q;
            store(velDir, vf5);
        } else {
            // 40141588 lui 0x4003 / 401415b8 addiu 12400 both relocate against the KERNEL DATA
            // import ZUnitVector; a sect=0 DATA import decodes +0x10 stale, so the decoded
            // 0x40033070 is really 0x40033060 = (0,0,1,0).
            store(velDir, load(::ZUnitVector));
        }
        store(randomOffset, VF00);

        const float rnd = ::kernel::iosGetRandom();
        randomOffset[0] = ((rnd + rnd) - 1.0f) * amplitude;

        store(scaledDir, vmulbc_x(load(velDir), qmtc2(-brakeAccel)));

        store(work->endPos, load(randomOffset));
        store(work->startAccel, load(scaledDir));
        store(work->endVel, VF00);

        store(work->startVel,
              vmulbc_x(load(work->velocity), qmtc2(::vu0::ps2_div(params->prevTimeScale, params->stateTimeScale))));

        work->curveTime = duration;
        store(work->startPos, load(work->position));

        // 40141654/5c relocate against gcGlobalVar (XFF sym#449, sect=5, symBase 0x40209000),
        // so 40141668 lwc1 f0,400(v0) reads gcGlobalVar+0x190.
        const float step = gcGlobal()->animeDelta * params->stateTimeScale;
        work->elapsedTime = step;
        // 40141684 is a bc1tl on `c.olt.s f22,f1`, so the store runs when duration is BELOW
        // the product: this raises work+0xa0 to a floor, it does not clamp it to a ceiling.
        if (duration < step) {
            work->curveTime = step;
        }

        AI_GetAccelC3XYZ(work->curveTime, &work->accelC[0], &work->startVel[0], &work->startAccel[0],
                         &work->startPos[0], &work->endPos[0], &work->endVel[0]);
        AI_GetAccelA3XYZ(work->curveTime, &work->accelA[0], &work->startVel[0], &work->startPos[0], &work->endPos[0],
                         &work->endVel[0], &work->accelC[0]);
        AI_GetAccelB3XYZ(work->curveTime, &work->accelB[0], &work->startVel[0], &work->startAccel[0],
                         &work->startPos[0], &work->endPos[0], &work->accelC[0]);
    }

    AI_GetPosition3XYZ(work->elapsedTime, &work->position[0], &work->accelA[0], &work->accelB[0], &work->accelC[0],
                       &work->startPos[0], &work->startVel[0]);
    AI_GetVelocity3XYZ(work->elapsedTime, &work->velocity[0], &work->accelA[0], &work->accelB[0], &work->accelC[0],
                       &work->startVel[0]);
}

}  // namespace gamecore
