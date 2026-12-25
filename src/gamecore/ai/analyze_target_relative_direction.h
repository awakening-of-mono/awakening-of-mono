#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../boot/gamecore_data.h"  // chkTime2Int
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector, ::ZeroVector
#include "../math/turn_and_pitch_from_dir_using.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {
inline void wormGroundCollisionTest(uint8_t* tmpWorkBytes, uint8_t* pos);
}  // 0x401f31f0

// Exact port of apply_move_type_y_offset (RETAIL GAMECORE 0x40213C78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401f3198 -- move types 4 and 5 set Y to work+0xC0 outright
// UPGRADED: mods -- apply_move_type_y_offset is hookable
inline void apply_move_type_y_offset(std::uint8_t* wormTmpWork, std::uint8_t* pos) {
    AOM_MOD_HOOK(apply_move_type_y_offset, wormTmpWork, pos);
    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(wormTmpWork);
    ::gamecore::WormCtrlWork* work = tmp->wormCtrlWork.get();
    std::int32_t type = static_cast<std::int32_t>(work->offsetMode);

    // sltiu (type - 2) < 2 -> tail j to the worm ground test with a0, a1 unchanged
    if (static_cast<std::uint32_t>(type - 2) < 2u) {
        ::gamecore::wormGroundCollisionTest(wormTmpWork, pos);
        return;
    }

    if (type == ::gamecore::kWormOffsetAddY) {
        *reinterpret_cast<float*>(pos + 4) = *reinterpret_cast<float*>(pos + 4) + work->offsetParamC0;
    } else if (static_cast<std::uint32_t>(type - 4) < 2u) {
        *reinterpret_cast<float*>(pos + 4) = work->offsetParamC0;
    }
}

// Exact port of analyzeTargetRelativeDirection (RETAIL GAMECORE 0x40211240)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F1B20 -- the near flag moves to +0x164, and +0x160 takes work+0x70 at the end
// UPGRADED: mods -- analyzeTargetRelativeDirection is hookable
inline void analyzeTargetRelativeDirection(uint8_t* tmpRaw) {
    AOM_MOD_HOOK(analyzeTargetRelativeDirection, tmpRaw);
    using namespace vu0;

    uint8_t* tmpBytes = tmpRaw;
    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(tmpBytes);

    // Phase 1: clear flag, load target
    tmp->nearTarget = 0;

    if (tmp->base.passageWork[0].addr == 0) {
        return;
    }
    uint8_t* v0_target = tmp->base.passageWork[0].get();

    ::gamecore::WormCtrlWork* const wormCtrl = tmp->wormCtrlWork.get();

    // Copy target position to sp+48 (s1) and process
    uint8_t s1_buf[16];  // sp+48
    store(s1_buf, load(v0_target));
    apply_move_type_y_offset(tmpBytes, s1_buf);

    // Phase 2: process source position and compute direction vectors
    uint8_t* v0_src = tmp->base.passageWork[1].get();
    vec4f vec1;  // sp+0
    vec4f vec2;  // sp+16

    if (tmp->base.passageWork[1].addr != 0) {
        // Path A: both +0x0c and +0x10 are non-null
        uint8_t s2_buf[16];  // sp+64
        store(s2_buf, load(v0_src));
        apply_move_type_y_offset(tmpBytes, s2_buf);

        uint8_t* refBase = reinterpret_cast<uint8_t*>(tmp->base.pathWork.get());
        vec4f refVec = load(refBase + 0x30);

        vec1 = vsub(load(s1_buf), refVec);
        vec2 = vsub(load(s2_buf), load(s1_buf));
    } else {
        // Path B: +0x10 is null, do distance check against look-at target
        uint8_t* lookupBase = reinterpret_cast<uint8_t*>(tmp->base.layoutClass.get());
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        uint8_t* lookatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lookupBase)->posPtr.addr));

        vec4f targetPos = load(s1_buf);
        vec4f lookatVec = load(lookatPtr);
        vec4f diff = vsub(targetPos, lookatVec);
        diff = vmul(diff, diff);  // vmul.xz, then vaddbc.x.z
        float dist = vsqrt(vaddbc_z(diff, diff).x);

        float radius = wormCtrl->attackParam;

        if (dist < radius) {
            // Target within collision radius — use original target directly
            store(s1_buf, load(v0_target));
            uint8_t* lookupBaseB = reinterpret_cast<uint8_t*>(tmp->base.layoutClass.get());
            uint8_t* lookatPtrB = ::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lookupBaseB)->posPtr.addr));
            vec1 = vsub(load(s1_buf), load(lookatPtrB));
            tmp->nearTarget = 1;
        } else {
            // Target outside radius — use ref position
            tmp->nearTarget = 0;
            uint8_t* refBase = reinterpret_cast<uint8_t*>(tmp->base.pathWork.get());
            vec1 = vsub(load(s1_buf), load(refBase + 0x30));
        }
        // Copy vec1 to vec2 (same for both branches)
        vec2 = vec1;
    }

    // Phase 3: normalize both, add, normalize sum
    vec1.w = 1.0f;
    vec2.w = 1.0f;

    vec4f norm1 = normalize3(vec1);
    vec4f norm2 = normalize3(vec2);

    vec4f sumVec = vadd(norm1, norm2);
    sumVec.w = 1.0f;
    vec4f normSum = normalize3(sumVec);

    // Phase 4: mat4 * all vectors (matrix at s0+0x20)
    uint8_t* matBase = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);
    vec4f matRow0 = load(matBase + 0);
    vec4f matRow1 = load(matBase + 16);
    vec4f matRow2 = load(matBase + 32);
    vec4f matRow3 = load(matBase + 48);

    float* t1_sum = tmp->localBisectDir;
    float* a0_vec1 = tmp->localTargetDir;
    float* a3_vec2 = tmp->localPathDir;
    float* v0_tgt = tmp->localAttainPos;
    float* a2_lookat = tmp->localSelfPos;
    float* v1_ref = tmp->localPathRefPos;

    // mat4 * normalized_sum → s0+0xe0
    store(t1_sum, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, normSum));

    // mat4 * normalized_vec1 → s0+0xd0
    store(a0_vec1, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm1));

    // mat4 * normalized_vec2 → s0+0xf0
    store(a3_vec2, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm2));

    // mat4 * original_target (s1_buf) → s0+0x100
    store(v0_tgt, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, load(s1_buf)));

    // mat4 * look-at target (*(*(s0+0x18)+0x134)) → s0+0x110
    uint8_t* lookupBase2 = reinterpret_cast<uint8_t*>(tmp->base.layoutClass.get());
    uint8_t* lookatPtr2 = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lookupBase2)->posPtr.addr));
    store(a2_lookat, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, load(lookatPtr2)));

    // mat4 * ref position (*(s0+4)+0x30) → s0+0x120
    uint8_t* refBase2 = reinterpret_cast<uint8_t*>(tmp->base.pathWork.get());
    store(v1_ref, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, load(refBase2 + 0x30)));

    // Phase 5: normalize the three transformed direction vectors
    store(t1_sum, normalize3(load(t1_sum)));
    store(a0_vec1, normalize3(load(a0_vec1)));
    store(a3_vec2, normalize3(load(a3_vec2)));

    // Phase 6: compute spherical angles via getTurnAndPitchFromDir
    // Call 1: from normalized mat*vec1 (at s0+0xd0 = a0_vec1)
    getTurnAndPitchFromDir(a0_vec1, &tmp->targetTurn, &tmp->targetPitch);

    // Transform global vector through secondary matrix at s0+0x60
    // v0 = ZUnitVector (DATA import)
    const float* globalVec = ::ZUnitVector;
    uint8_t* matBase2 = reinterpret_cast<uint8_t*>(tmp->base.rotMatrix);
    vec4f row0_2 = load(matBase2 + 0);
    vec4f row1_2 = load(matBase2 + 16);
    vec4f row2_2 = load(matBase2 + 32);
    vec4f row3_2 = load(matBase2 + 48);

    store(tmp->forwardDir, mat4_mul_vec4(row0_2, row1_2, row2_2, row3_2, load(globalVec)));

    // Call 2: from mat*globalVec (at s0+0x140)
    getTurnAndPitchFromDir(tmp->forwardDir, &tmp->forwardTurn, &tmp->forwardPitch);
    tmp->rotAngleLimit = wormCtrl->rotParam70;  // 0x402115D0
}

// Exact port of buildRotationMatrixAccumulator (RETAIL GAMECORE 0x402115F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F1ED0 -- worm move control work offsets
// UPGRADED: mods -- buildRotationMatrixAccumulator is hookable
inline int32_t buildRotationMatrixAccumulator(uint8_t* outPos, uint8_t* tmpRaw) {
    AOM_MOD_HOOK(buildRotationMatrixAccumulator, outPos, tmpRaw);
    using namespace vu0;

    alignas(16) float sp0[4][4];
    alignas(16) float adjBuf[4];  // sp+64
    alignas(16) float sp50[4][4];
    alignas(16) float scaledBuf[4];  // sp+144

    float const TWO = 2.0f;
    float stepDt;
    std::memcpy(&stepDt, &::chkTime2Int[0], 4);

    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(tmpRaw);
    float turnAngle = tmp->targetTurn;
    ::gamecore::WormCtrlWork* body = tmp->wormCtrlWork.get();

    float f0 = std::fabs(turnAngle);
    float f1 = tmp->targetPitch;
    float f20 = body->rotParam70;
    float ratioBias = body->rotParam6C;
    f1 = std::fabs(f1);
    float elapsed = 0.0f;

    float turnRatio = ::vu0::ps2_div(f0, f20);
    f1 = ::vu0::ps2_div(f1, f20);
    f0 = turnRatio + ratioBias;

    // Check if ratio + bias exceeds 2.0
    if (TWO < f0 || TWO < f1 + ratioBias) {
        // Fast path: copy s1[0x100] to output
        vec4f fallback = load(tmp->localAttainPos);
        store(outPos, fallback);
        return 0;
    }

    float stepTime;
    float turnStep = f20;

    if (turnRatio < f1) {
        stepTime = f1;
        turnStep = f20 * ::vu0::ps2_div(turnRatio, stepTime);
    } else {
        stepTime = turnRatio;
        f20 = ::vu0::ps2_div(f1, stepTime);
    }

    if (0.0f <= turnAngle) {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp0), -turnStep * stepDt);
    } else {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp0), turnStep * stepDt);
    }

    if (0.0f <= tmp->targetPitch) {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp50), f20 * stepDt);
    } else {
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp50), -f20 * stepDt);
    }

    // ---- Matrix multiply: combine both 4x4 matrices into stack ----
    {
        vec4f mr0 = load(sp0[0]);
        vec4f mr1 = load(sp0[1]);
        vec4f mr2 = load(sp0[2]);
        vec4f mr3 = load(sp0[3]);

        vec4f mc0 = load(sp50[0]);
        vec4f mc1 = load(sp50[1]);
        vec4f mc2 = load(sp50[2]);
        vec4f mc3 = load(sp50[3]);

        // Multiply: result = mr * mc (4 columns, each mat4_mul_vec4)
        store(sp0[0], mat4_mul_vec4(mr0, mr1, mr2, mr3, mc0));
        store(sp0[1], mat4_mul_vec4(mr0, mr1, mr2, mr3, mc1));
        store(sp0[2], mat4_mul_vec4(mr0, mr1, mr2, mr3, mc2));
        store(sp0[3], mat4_mul_vec4(mr0, mr1, mr2, mr3, mc3));
    }

    // Copy ZeroVector (DATA import) to s0 output
    const float* globalVec = ::ZeroVector;
    {
        // lq v0,0(v1); sq v0,0(s0) — 128 bit copy
        vec4f gv = load(globalVec);
        store(outPos, gv);
    }

    // Load adjustment vector from s1[0xe0]
    {
        vec4f adjVec = load(tmp->localBisectDir);
        store(adjBuf, adjVec);
    }

    float body94 = body->moveSpeed;
    {
        vec4f vf5 = load(adjBuf);
        vf5 = vmulbc_xyz_x(vf5, qmtc2(body94));
        store(adjBuf, vf5);
    }

    // Negate and store adjusted vector
    float ax = adjBuf[0];
    float ay = adjBuf[1];
    float az = adjBuf[2];

    adjBuf[0] = -ax;
    adjBuf[1] = -ay;
    adjBuf[2] = -az;
    adjBuf[3] = 1.0f;  // 0x3f80

    // Scale by f21 again
    {
        vec4f vf5 = load(adjBuf);
        vf5 = vmulbc_xyz_x(vf5, qmtc2(stepDt));  // 0x401f20ec: w keeps the 1.0
        store(adjBuf, vf5);
    }

    // 0x40211828: the step vector at sp+64 is accumulated and rotated, not the work.
    while (elapsed < stepTime) {
        store(outPos, vadd(load(outPos), load(adjBuf)));
        elapsed += stepDt;
        store(adjBuf, mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(adjBuf)));
    }

    // Load body[0x6c], negate, scale ZUnitVector and add to s0
    {
        float body6c = -body->rotParam6C;
        const float* globalVec2 = ::ZUnitVector;

        vec4f vf5 = load(globalVec2);
        vf5 = vmulbc_xyz_x(vf5, qmtc2(body6c));
        store(scaledBuf, vf5);

        // s0 += scaled global vector
        vec4f outPosVec = load(outPos);
        outPosVec = vadd(outPosVec, load(scaledBuf));
        store(outPos, outPosVec);
    }

    // Compute length of s0 and check against s1[0xc0]
    {
        vec4f vf7 = load(outPos);
        float len = vsqrt(dot3(vf7, vf7));

        if (tmp->base.movePathWork.reachRadius >= len) {
            // Under threshold: add s1[0x100] to s0 and set w=1, return 1
            vec4f outPosVec = load(outPos);
            outPosVec = vadd(outPosVec, load(tmp->localAttainPos));
            store(outPos, outPosVec);
            *reinterpret_cast<float*>(outPos + 12) = 1.0f;
            return 1;
        }
    }

    // Over threshold: fallback — copy s1[0x100] to s0
    {
        vec4f fallback = load(tmp->localAttainPos);
        store(outPos, fallback);
    }

    return 0;
}
