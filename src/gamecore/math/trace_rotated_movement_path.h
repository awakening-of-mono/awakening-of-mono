#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../motion/move_ctrl_work_struct.h"

namespace kernel {
struct Mat4;
inline void iosRotMatrixY(Mat4& out, float angle);  // 0x4000D018
}  // namespace kernel

// Exact port of traceRotatedMovementPath (RETAIL GAMECORE 0x4020B2B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBC78 -- horse move work offsets
// UPGRADED: mods -- traceRotatedMovementPath is hookable
inline void traceRotatedMovementPath(float* outPos, int32_t horseTmpWorkAddr) {
    AOM_MOD_HOOK(traceRotatedMovementPath, outPos, horseTmpWorkAddr);
    using namespace vu0;

    // 0x4020b30c: the sect 8 cell chkTime2Int, 0x3D088888 = 1/30.
    float chkTime = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::chkTime2Int));
    float stepTime = 0.0f;
    ::gamecore::HorseTmpWork* const tmp =
        ::kernel::ps2mem::ps2ptr<::gamecore::HorseTmpWork>(static_cast<std::uint32_t>(horseTmpWorkAddr));
    float bisectTurn = tmp->bisectTurnAngle;
    ::gamecore::HorseCtrlWork* const horseCtrl = tmp->horseCtrlWork.get();
    float rotLimit = horseCtrl->rotationLimit;

    // Build 2D rotation matrix from angle
    alignas(16) float rotMat[4][4] = {};
    if (0.0f <= bisectTurn) {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMat), ps2_fmul(-rotLimit, chkTime));
    } else {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMat), ps2_fmul(rotLimit, chkTime));
    }

    std::memcpy(outPos, ::ZeroVector, 16);

    // Load velocity and scale by speed factor
    vec4f vel = load(tmp->localBisectDir);
    float speed = horseCtrl->interpSpeed;  // 4020b350
    vec4f step = vmulbc_xyz_x(vel, qmtc2(speed));

    // Negate x and z
    float negX = -step.x;
    float negZ = -step.z;
    step.x = negX;
    step.z = negZ;
    step.w = 1.0f;

    // Scale by chkTime
    step = vmulbc_xyz_x(step, qmtc2(chkTime));

    // vf14..vf17 are the matrix's memory rows sp+0x00..0x30, weighted by step.xyzw.
    vec4f r0 = load(rotMat[0]);
    vec4f r1 = load(rotMat[1]);
    vec4f r2 = load(rotMat[2]);
    vec4f r3 = load(rotMat[3]);

    // Iterate: step along direction, rotate each step
    float totalSteps = bisectTurn < 0.0f ? -bisectTurn : bisectTurn;
    totalSteps = ::vu0::ps2_div(totalSteps, rotLimit);
    while (stepTime < totalSteps) {
        vec4f pos = load(outPos);
        pos = vadd(pos, step);
        store(outPos, pos);
        stepTime = ps2_fadd(stepTime, chkTime);

        // Rotate step vector for next iteration
        step = mat4_mul_vec4(r0, r1, r2, r3, step);
    }

    // Add end offset from horseTmpWorkAddr+0x100
    vec4f endOff = load(tmp->localAttainPos);
    vec4f finalPos = vadd(load(outPos), endOff);
    store(outPos, finalPos);
    outPos[3] = 1.0f;
}
