#pragma once

#include "../../kernel/math/ios_math_constants.h"  // ZeroVector, XUnitVector, YUnitVector
#include "../../kernel/math/vu0_intrinsics.h"
#include "ai_util.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../effects/death_tentacle_work_struct.h"

// Exact port of generateAITrajectoryPath (PREVIEW GAMECORE 0x40142E68)
// Name invented: not in the binary
// UPGRADED: mods -- generateAITrajectoryPath is hookable
inline void generateAITrajectoryPath(void* ctx, int32_t count) {
    AOM_MOD_HOOK(generateAITrajectoryPath, ctx, count);
    using namespace vu0;
    ::gamecore::DeathTentacleNodeWork* const nodeWork = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(ctx);
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const float k1_30 = __builtin_bit_cast(float, 0x3D08AB85u);
    float stepScale = dt * nodeWork->stateTimeScale;
    if (stepScale == 0.0f)
        stepScale = nodeWork->stateTimeScale * k1_30;  // 40142efc

    for (int32_t i = 0; i < count; ++i)  // 40142f58
        store((::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + i * 16),
              load(nodeWork->motion.curve00.endPos));
    const int32_t total = nodeWork->pointCount;
    if (!(count < total))
        return;
    if (count > 0)
        store((::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + (count - 1) * 16),
              load(nodeWork->motion.curve00.endPos));  // 40142f98
    store((::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + count * 16),
          load(nodeWork->motion.targetPos));  // 40142ff4
    const int32_t first = count + 1;
    const int32_t n = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(nodeWork->motion.targetDist,
                                                        nodeWork->segmentLength));  // 40143024

    alignas(16) float rotAxis[4] = {};  // sp+128: a step with a straight bend keeps the previous axis
    for (int32_t pointIdx = first; pointIdx < nodeWork->pointCount; ++pointIdx) {
        uint8_t* const cur = (::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + pointIdx * 16);
        uint8_t* const prev = (::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + (pointIdx - 1) * 16);
        if (!(pointIdx < n)) {
            if (n > 0)
                store(cur,
                      load((::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->prevPoints.addr) +
                            (pointIdx - n) * 16)));  // 401430a8..c0
        } else {
            const float t =
                ::vu0::ps2_div(stepScale * static_cast<float>(pointIdx + 1), static_cast<float>(n + 1));  // 40143104
            alignas(16) float pos[4] = {};                                                                // sp+160
            ::gamecore::AI_GetPosition3XYZ(nodeWork->motion.curve00.elapsedTime - t, pos,
                                           &nodeWork->motion.curve00.accelA[0], &nodeWork->motion.curve00.accelB[0],
                                           &nodeWork->motion.curve00.accelC[0], &nodeWork->motion.curve00.startPos[0],
                                           &nodeWork->motion.curve00.startVel[0]);  // 40143130
            alignas(16) float vel[4];                                               // sp+192
            ::gamecore::AI_GetVelocity3XYZ(nodeWork->motion.curve00.elapsedTime - t, vel,
                                           &nodeWork->motion.curve00.accelA[0], &nodeWork->motion.curve00.accelB[0],
                                           &nodeWork->motion.curve00.accelC[0],
                                           &nodeWork->motion.curve00.startVel[0]);  // 40143158
            alignas(16) float off[4];                                               // sp+176
            if (0.0f < nodeWork->motion.curveB0.curveTime) {
                ::gamecore::AI_GetPosition3XYZ(nodeWork->motion.curveB0.elapsedTime - t, off,
                                               &nodeWork->motion.curveB0.accelA[0], &nodeWork->motion.curveB0.accelB[0],
                                               &nodeWork->motion.curveB0.accelC[0],
                                               &nodeWork->motion.curveB0.startPos[0],
                                               &nodeWork->motion.curveB0.startVel[0]);  // 40143190
            } else {
                store(off, VF00);  // 401431a4
            }
            alignas(16) float dir[4];  // sp+208
            {
                const vec4f v = load(vel);
                store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
            }
            vec4f oq;
            {
                // GetDifferencialQuaternion from dir against +0xC0 and the X or Y unit vector picked by
                // +0xC0's x (0x401431D8..0x40143224), then q(+0xA0) * that (0x4014324C..0x40143270).
                const float x = nodeWork->baseDir[0];
                const float* pick = (x < 0.0f) ? ((-0.5f < x) ? ::XUnitVector : ::YUnitVector)
                                               : ((x < 0.5f) ? ::XUnitVector : ::YUnitVector);
                alignas(16) float axis[4];
                store(axis, load(pick));
                alignas(16) float dq[4];
                ::kernel::GetDifferencialQuaternionWithNoRegularize(dq, dir, &nodeWork->baseDir[0], axis);
                oq = quat_mul(load(nodeWork->orientQuat), load(dq));
            }
            const vec4f r = quat_matrix_mul(oq, load(off));
            const vec4f p = load(pos);
            vec4f c = vadd(p, r);  // vadd.xyz 40143314
            c.w = 1.0f;            // 4014331c
            store(cur, c);
        }

        const vec4f stepRaw = vsub(load(cur), load(prev));  // sp+0, 40143334..60
        const vec4f stepDir = vmove_xyz(stepRaw, vmulq(stepRaw, vrsqrt(VF00.w, dot3(stepRaw, stepRaw))));
        const vec4f step = vmulbc_x(stepDir, qmtc2(nodeWork->segmentLength));  // sp+16
        store(cur, vadd(load(prev), step));                                    // 40143388

        vec4f fwd;  // sp+80
        if (pointIdx == first) {
            if (nodeWork->state < 8) {
                fwd = load(nodeWork->motion.targetVel);
            } else {
                alignas(16) float dir[4];
                {
                    const vec4f v = load(nodeWork->motion.curve00.startAccel);
                    store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
                }
                vec4f oq;
                {
                    // GetDifferencialQuaternion from dir against +0xC0 and the X or Y unit vector picked by
                    // +0xC0's x (0x401431D8..0x40143224), then q(+0xA0) * that (0x4014324C..0x40143270).
                    const float x = nodeWork->baseDir[0];
                    const float* pick = (x < 0.0f) ? ((-0.5f < x) ? ::XUnitVector : ::YUnitVector)
                                                   : ((x < 0.5f) ? ::XUnitVector : ::YUnitVector);
                    alignas(16) float axis[4];
                    store(axis, load(pick));
                    alignas(16) float dq[4];
                    ::kernel::GetDifferencialQuaternionWithNoRegularize(dq, dir, &nodeWork->baseDir[0], axis);
                    oq = quat_mul(load(nodeWork->orientQuat), load(dq));
                }
                const vec4f r = quat_matrix_mul(oq, load(nodeWork->motion.curve160.velocity));
                const vec4f z = load(::ZeroVector);
                fwd = vadd(z, r);  // vadd.xyz 40143524
                fwd.w = 1.0f;
            }
            fwd = vmove_xyz(fwd, vmulq(fwd, vrsqrt(VF00.w, dot3(fwd, fwd))));
            fwd = {-fwd.x, -fwd.y, -fwd.z, fwd.w};
        } else {
            fwd = vsub(
                load(prev),
                load((::kernel::ps2mem::ps2ptr<uint8_t>(nodeWork->points.addr) + (pointIdx - 2) * 16)));  // 40143590
            fwd = vmove_xyz(fwd, vmulq(fwd, vrsqrt(VF00.w, dot3(fwd, fwd))));
        }

        const float c = fwd.x * stepDir.x + fwd.y * stepDir.y + fwd.z * stepDir.z;  // 401435e8
        const float angle = ::kernel::iosGetACosfExact(c);
        const float bend = 0.45f + (1.0f - 0.45f) * c;  // 4014361c
        float turn = 10000.0f * (1.0f - (bend + 1.0f) * 0.5f);
        float speed;
        if (nodeWork->state < 5) {
            speed = nodeWork->moveSpeed;
        } else {
            const vec4f v = load(nodeWork->motion.curve00.velocity);
            speed = ::vu0::ps2_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
        }
        speed = speed * nodeWork->stateTimeScale * __builtin_bit_cast(float, 0x3DCCCCCCu);
        if (speed < 1.0f)
            speed = 1.0f;
        if (__builtin_bit_cast(float, 0x3F8CCCCCu) < speed)
            speed = __builtin_bit_cast(float, 0x3F8CCCCCu);
        turn = turn * speed;
        float maxStep = (900.0f < turn) ? 900.0f : turn;
        maxStep = maxStep * 0.5f * k1_30 * k1_30;
        if (bend != 1.0f) {
            if (bend == -1.0f) {
                store(rotAxis, VF00);
                maxStep = 0.0f;
            } else {
                const vec4f cr = {fwd.y * stepDir.z - fwd.z * stepDir.y, fwd.z * stepDir.x - fwd.x * stepDir.z,
                                  fwd.x * stepDir.y - fwd.y * stepDir.x, 0.0f};
                store(rotAxis, vmove_xyz(cr, vmulq(cr, vrsqrt(VF00.w, dot3(cr, cr)))));
            }
        }
        if (angle < maxStep)
            maxStep = angle;
        alignas(16) float q[4];  // sp+144
        ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(q, rotAxis, ::kernel::iosGetCosf(maxStep));
        store(cur, vadd(load(prev), quat_matrix_mul(load(q), step)));  // 401437fc
    }
}
