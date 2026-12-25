#pragma once
#include "geom_vu0_decls.h"
#include <cmath>
#include <cstring>
#include "../motion/move_ctrl_work_struct.h"

namespace kernel {
struct Mat4;
void iosRotMatrixY(Mat4& out, float angle);
}  // KERNEL 0x4000D018

namespace gamecore {

// Exact port of computeSpiralPathRotation (RETAIL GAMECORE 0x40207D90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E8AE0 -- the same instructions at the retail address
// UPGRADED: mods -- computeSpiralPathRotation is hookable
inline void computeSpiralPathRotation(float* outVec, uint8_t* obj) {
    AOM_MOD_HOOK(computeSpiralPathRotation, outVec, obj);
    ::gamecore::FastLegTmpWork* const tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(obj);
    using namespace vu0;

    alignas(16) float sp0[4][4];  // the Y rotation
    alignas(16) float sp40[4];    // the step vector

    float elapsed = 0.0f;
    const float turn = tmp->bisectTurnAngle;
    uint8_t* const fastCtrlRaw =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->fastLegCtrlWork.addr));
    ::gamecore::FastLegCtrlWork* const fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(fastCtrlRaw);
    const float turnRate = fast->turnRate;
    const float turnTime = ::vu0::ps2_div(std::fabs(turn), turnRate);
    const float timeStep =
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::chkTime2Int));  // chkTime2Int

    // 0x40207DC8 `c.ole.s f21,f0` with f21 = 0: a non-negative turn rotates by the negated step.
    ::kernel::Mat4& rotMat = *reinterpret_cast<::kernel::Mat4*>(sp0);
    if (0.0f <= turn) {
        ::kernel::iosRotMatrixY(rotMat, -turnRate * timeStep);
    } else {
        ::kernel::iosRotMatrixY(rotMat, turnRate * timeStep);
    }

    store(outVec,
          load(::kernel::ps2mem::ps2ptr<const uint8_t>(
              static_cast<std::uint32_t>(cell::kernel::ZeroVector))));  // ZeroVector

    float* const step = sp40;
    std::memcpy(step, tmp->localBisectDir, 16);
    store(step, vmulbc_xyz_x(load(step), qmtc2(fast->interpSpeed)));
    float* const stepF = step;
    const float x = stepF[0];
    const float z = stepF[2];
    stepF[3] = 1.0f;
    stepF[0] = -x;
    stepF[2] = -z;
    store(step, vmulbc_xyz_x(load(step), qmtc2(timeStep)));

    while (elapsed < turnTime) {
        store(outVec, vadd(load(outVec), load(step)));
        elapsed += timeStep;
        store(step, mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(step)));
    }

    // 0x40207E80 / 0x40207EDC: the closing add is the character position at +0x100, not the step.
    store(outVec, vadd(load(outVec), load(tmp->localAttainPos)));
    outVec[3] = 1.0f;
}
}  // namespace gamecore
