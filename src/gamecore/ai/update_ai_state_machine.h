#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/ios_math.h"         // ::kernel::iosGetRandom (KERNEL 0x400117F8),
#include "../effects/death_tentacle_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
// ::kernel::iosGetDRandomVector (KERNEL 0x40011868)
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint / ::XUnitVectorInv (KERNEL .rodata)

namespace manager {
inline const float*
GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // 0x402AC758, geometry/geometry_pointer.h:56
inline void GetGeometryPointerPosition(float* out,
                                       ::manager::GeometryPointer* geo);  // 0x402ABC88, manager/game_util.h:88
}
namespace kernel {
inline void GetQuaternionFromMatrix(float* q, const float* m);  // 0x4000FFE0, kernel_decls.h:4449
}
namespace gamecore {
inline void AI_GetRandomCircleOfsXZ(float minRadius, float maxRadius, float* out);  // 0x4018BFB0
}

// Exact port of updateAiStateMachine (RETAIL GAMECORE 0x40144728)
// Name invented: not in the binary
// UPGRADED: mods -- updateAiStateMachine is hookable
// The jump table 0x4020B980 is indexed by state - 1 (0x4013EBF0); states 1..10.
inline void updateAiStateMachine(::gamecore::DeathTentacleNodeWork* node) {
    AOM_MOD_HOOK(updateAiStateMachine, node);
    using namespace vu0;
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190

    switch (node->state) {
    case ::gamecore::kDeathTentacleExtend:
    case ::gamecore::kDeathTentacleRise:
    case ::gamecore::kDeathTentacleSway:  // 4013ec18 / ec38 / ec58
        if (node->stateDuration <= node->stateTime)
            node->state = node->state + 1;
        return;
    case ::gamecore::kDeathTentacleReach:  // 4013ec78
        if (node->stateDuration <= node->stateTime + dt * node->stateTimeScale)
            node->state = ::gamecore::kDeathTentacleNearPlayer;
        return;
    case ::gamecore::kDeathTentacleNearPlayer: {  // 4013eca8
        const vec4f d = vsub(load(::kernel::ps2mem::ps2ptr<const uint8_t>(
                                 ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                               static_cast<const uint32_t>(node->playerObj))))
                                     ->posPtr.addr)),
                             load(node->motion.curve00.position));
        if (!(dot3(d, d) < 9.0f))
            return;
        // The quaternion at *(lc+0x13C) applied to ZUnitVector (0x4013ED10..84).
        const vec4f q = load(::kernel::ps2mem::ps2ptr<const uint8_t>(
            ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<const uint32_t>(node->playerObj))))
                ->quatPtr.addr));
        const vec4f fwd = quat_matrix_mul(q, load(::ZUnitVector));
        const vec4f v = load(node->motion.curve00.velocity);
        const vec4f n = vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v))));
        const float c = dot3(n, fwd);
        if (__builtin_bit_cast(float, 0xBF7C1C5Bu) < c)
            node->state = ::gamecore::kDeathTentacleCurl;
        else
            node->state = (n.y < __builtin_bit_cast(float, 0xBF3504F1u)) ? ::gamecore::kDeathTentacleCurl
                                                                         : ::gamecore::kDeathTentacleToEnd;
        return;
    }
    case ::gamecore::kDeathTentacleCurl:  // 4013ee20
        if (node->stateDuration <= node->stateTime)
            node->state = ::gamecore::kDeathTentacleToEnd;
        return;
    case ::gamecore::kDeathTentacleToEnd: {  // 4013ee40
        const vec4f d = vsub(load(node->motion.curve00.position), load(node->motion.curve00.endPos));
        const float dist = vsqrt(dot3(d, d));
        const vec4f v = load(node->motion.curve00.velocity);
        const float step = vsqrt(dot3(v, v)) * (dt * node->stateTimeScale);
        if (dist <= step || node->motion.curve00.curveTime < node->motion.curve00.elapsedTime)
            node->state = ::gamecore::kDeathTentacleFollowPoints;
        return;
    }
    case ::gamecore::kDeathTentacleFollowPoints:  // 4013eee8
        if (!(node->motion.curPointIndex < node->pointCount))
            node->state = ::gamecore::kDeathTentacleFinish;
        return;
    case ::gamecore::kDeathTentacleFinish: {  // 4013ef08
        if (node->stateDuration <= node->stateTime)
            node->finished = 1;
        bool all = true;
        for (uint32_t m = node->owner->headNode.addr; m != 0u;
             m = ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(m)->nextNode.addr) {
            if (::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(m)->finished == 0)
                all = false;
        }
        if (all)
            node->state = ::gamecore::kDeathTentacleDone;
        return;
    }
    default:
        return;
    }
}

// Exact port of calcCameraTargetBasis (RETAIL GAMECORE 0x40144D48)
// Name invented: not in the binary
// UPGRADED: mods -- calcCameraTargetBasis is hookable
inline void calcCameraTargetBasis(::gamecore::DeathTentacleNodeWork* node, uint8_t* outEndPos, uint8_t* outDir) {
    AOM_MOD_HOOK(calcCameraTargetBasis, node, outEndPos, outDir);
    using namespace vu0;
    const vec4f base = load(node->basePos);
    const vec4f d = vsub(load(node->targetPos), base);
    const float lenSq = dot3(d, d);
    const float len = vsqrt(lenSq);
    alignas(16) float dir[4];  // sp+16
    store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, lenSq))));
    const vec4f ref = load(node->baseDir);
    const float c = dot3(load(dir), ref);

    vec4f axis;  // sp+32
    const bool cross =
        (c < 0.0f) ? (__builtin_bit_cast(float, 0xBF7FBE76u) < c) : (c < __builtin_bit_cast(float, 0x3F7FBE76u));
    if (cross) {
        const vec4f cr = vopmsub(vopmula(load(dir), ref), ref, load(dir));  // vsub.w zeroes w
        axis = vmove_xyz(cr, vmulq(cr, vrsqrt(VF00.w, dot3(cr, cr))));
    } else {
        alignas(16) float qd[4];  // sp+48
        ::kernel::GetDifferencialQuaternionWithNoRegularize(qd, ::YUnitVector, dir, ::XUnitVector);
        // The VU0 quaternion-to-matrix sequence (0x4013F398..0x4013F408) applied to ZUnitVector.
        vec4f r0, r1, r2;
        quat_matrix_rows({-qd[0], -qd[1], -qd[2], qd[3]}, r0, r1, r2);
        axis = mat4_mul_vec4(r0, r1, r2, VF00, load(::ZUnitVector));
    }

    const float half = ::kernel::iosGetACosfExact(c) * 0.5f;
    const int16_t angle = static_cast<int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(half * 32768.0f, 0x1.921fb4p+1f)));
    alignas(16) float q[4];  // sp+0
    alignas(16) float axisBuf[4];
    store(axisBuf, axis);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(q, angle, axisBuf);

    vec4f out;
    {  // the same sequence again (0x4013F468..0x4013F4D4)
        vec4f r0, r1, r2;
        quat_matrix_rows(load(q), r0, r1, r2);
        out = mat4_mul_vec4(r0, r1, r2, VF00, ref);
    }
    const float s = len * 0.5f;
    out = {out.x * s + base.x, out.y * s + base.y, out.z * s + base.z, out.w * s};
    store(outEndPos, out);
    store(outDir, load(dir));
}

// External declarations for buildCameraProjectionBasis dependencies

// Exact port of buildCameraProjectionBasis (RETAIL GAMECORE 0x401455B0)
// Name invented: not in the binary
// UPGRADED: mods -- buildCameraProjectionBasis is hookable
inline void buildCameraProjectionBasis(uint8_t* nodeBytes, uint8_t* curveBytes) {
    AOM_MOD_HOOK(buildCameraProjectionBasis, nodeBytes, curveBytes);
    // 0x4013fc38 lui v0,0x4021 + its paired addiu (R_MIPS_HI16/LO16 on sym#449 'gcGlobalVar',
    // sect=5, symBase=0x40209000) => v0 = 0x40209000; 0x4013fc5c and 0x4013fc70 lwc1 f,400(v0)
    // => *(float*)(gcGlobalVar+0x190) = 0x40209190.
    using namespace vu0;

    ::gamecore::DeathTentacleNodeWork* s1 =
        reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeBytes);  // input object
    uint8_t* s2 = curveBytes;                                             // output work buffer
    ::gamecore::DeathTentacleCurve* const s2Obj = reinterpret_cast<::gamecore::DeathTentacleCurve*>(s2);
    uint8_t* startVel = reinterpret_cast<uint8_t*>(&s2Obj->startVel[0]);  // scaled position output
    float accelLen = 2.0f;                                                // constant 2.0 (0x40000000)

    // 1. Scale vector at s2+0x90 by ratio s1[0x354] / s1[0x350]
    float ratio = ::vu0::ps2_div(s1->prevTimeScale, s1->stateTimeScale);
    vec4f vf5 = load(s2Obj->velocity);
    vec4f vf6 = qmtc2(ratio);
    vf5 = vmulbc_x(vf5, vf6);  // vf5.xyzw *= ratio
    store(startVel, vf5);

    // 2. Copy quadword s2[0x80:0x90] to s2[0x50:0x60]
    uint8_t tempBuf[16];
    std::memcpy(tempBuf, s2Obj->position, 16);
    std::memcpy(s2Obj->startPos, tempBuf, 16);

    // 3. Initialize and normalize two stack vectors
    uint8_t stack0[16] = {};  // sp+0
    uint8_t stack1[16] = {};  // sp+0x10 (s0 alias)
    ::kernel::iosGetDRandomVector(reinterpret_cast<float*>(stack0));
    ::kernel::iosGetDRandomVector(reinterpret_cast<float*>(stack1));

    *reinterpret_cast<float*>(stack0 + 4) = 0.0f;
    vf5 = load(stack0);
    store(stack0, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));

    vec4f s0_vec = load(stack1);
    store(stack1, vmove_xyz(s0_vec, vmulq(s0_vec, vrsqrt(VF00.w, dot3(s0_vec, s0_vec)))));

    s0_vec = vmulbc_x(load(stack1), qmtc2(__builtin_bit_cast(float, 0x3E4CCCCCu)));
    store(stack1, s0_vec);

    uint8_t* endPos = reinterpret_cast<uint8_t*>(&s2Obj->endPos[0]);
    store(endPos, vadd(load(s1->targetPos), s0_vec));

    uint8_t* s0_out = reinterpret_cast<uint8_t*>(&s2Obj->startAccel[0]);
    const vec4f vf5_s3 = load(endPos);
    store(s0_out, vmove_xyz(vf5_s3, vsub(vf5_s3, load(s1->basePos))));

    reinterpret_cast<int32_t&>(s2Obj->startAccel[1]) = 0;

    const vec4f viewDir = load(s0_out);
    store(s0_out, vmove_xyz(viewDir, vmulq(viewDir, vrsqrt(VF00.w, dot3(viewDir, viewDir)))));

    // vsubbc.w.x writes only vf8.w, so 1 - t is the w lane alone.
    const vec4f lerpT = qmtc2(__builtin_bit_cast(float, 0x3F4CCCCCu));
    const vec4f vf8 = vmove_w(VF00, vsubbc_x(VF00, lerpT));
    store(s0_out, vmaddbc_w(vmulabc_x(load(s0_out), lerpT), load(stack0), vf8));

    s2Obj->startAccel[1] = __builtin_bit_cast(float, 0x3DCCCCCCu);

    vec4f blended2 = load(s0_out);
    vf6 = qmtc2(::vu0::ps2_div(accelLen, vsqrt(dot3(blended2, blended2))));
    blended2 = vmulbc_x(blended2, vf6);
    store(s0_out, blended2);

    // 10. Store identity quaternion {0,0,0,1} at s2+0x70
    uint8_t* endVel = reinterpret_cast<uint8_t*>(&s2Obj->endVel[0]);
    store(endVel, VF00);

    // 11. s2[0xa0] = s1[0x44]; s2[0xa4] = global * s1[0x350]
    float val_44 = s1->stateDuration;
    s2Obj->curveTime = val_44;

    float globalVal = gcGlobal()->animeDelta * s1->stateTimeScale;
    s2Obj->elapsedTime = globalVal;

    // Clamp: if s2[0xa0] < globalVal, use globalVal
    if (val_44 < globalVal) {
        s2Obj->curveTime = globalVal;
    }

    uint8_t* startPos = reinterpret_cast<uint8_t*>(&s2Obj->startPos[0]);
    uint8_t* accelC = reinterpret_cast<uint8_t*>(&s2Obj->accelC[0]);
    float curveTime = s2Obj->curveTime;

    ::gamecore::AI_GetAccelC3XYZ(curveTime, reinterpret_cast<float*>(accelC), reinterpret_cast<const float*>(startVel),
                                 reinterpret_cast<const float*>(s0_out), reinterpret_cast<const float*>(startPos),
                                 reinterpret_cast<const float*>(endPos), reinterpret_cast<const float*>(endVel));
    ::gamecore::AI_GetAccelA3XYZ(curveTime, &s2Obj->accelA[0], reinterpret_cast<const float*>(startVel),
                                 reinterpret_cast<const float*>(startPos), reinterpret_cast<const float*>(endPos),
                                 reinterpret_cast<const float*>(endVel), reinterpret_cast<const float*>(accelC));
    ::gamecore::AI_GetAccelB3XYZ(curveTime, &s2Obj->accelB[0], reinterpret_cast<const float*>(startVel),
                                 reinterpret_cast<const float*>(s0_out), reinterpret_cast<const float*>(startPos),
                                 reinterpret_cast<const float*>(endPos), reinterpret_cast<const float*>(accelC));
}

// Exact port of computeOrientationBasis (RETAIL GAMECORE 0x40144AC8)
// Name invented: not in the binary
// UPGRADED: mods -- computeOrientationBasis is hookable
inline void computeOrientationBasis(::gamecore::DeathTentacleNodeWork* node, ::gamecore::DeathTentacleWork* tentacle,
                                    int32_t pointIndex) {
    AOM_MOD_HOOK(computeOrientationBasis, node, tentacle, pointIndex);
    using namespace vu0;

    uint8_t* basePos = reinterpret_cast<uint8_t*>(&node->basePos[0]);      // offset position output
    uint8_t* baseDir = reinterpret_cast<uint8_t*>(&node->baseDir[0]);      // basis direction output
    uint8_t* originPos = reinterpret_cast<uint8_t*>(&node->originPos[0]);  // position copy area
    uint8_t* targetPos = reinterpret_cast<uint8_t*>(&node->targetPos[0]);  // target/quat copy area

    // Copy input quaternion (tentacle[0:16]) to node + 0xe0 and + 0xd0
    uint64_t lo = *reinterpret_cast<uint64_t*>(&tentacle->originPos[0]);
    uint64_t hi = *reinterpret_cast<uint64_t*>(&tentacle->originPos[2]);
    *reinterpret_cast<uint64_t*>(&node->targetPos[0]) = lo;
    *reinterpret_cast<uint64_t*>(&node->targetPos[2]) = hi;
    *reinterpret_cast<uint64_t*>(&node->originPos[0]) = lo;
    *reinterpret_cast<uint64_t*>(&node->originPos[2]) = hi;

    node->emergingFromBase = 1;
    node->targetPos[1] += 10.0f;  // Add 10 to target Y
    node->endPointIndex = 0;
    reinterpret_cast<int32_t&>(node->endPointPos) = 0;
    reinterpret_cast<int32_t&>(node->startPointPos) = 0;
    node->startPointIndex = 0;
    node->advanceStartPoint = 0;

    int32_t count = tentacle->damagePointCount;
    if (count < 1) {
        // Random path: generate random offset and random direction
        float randVec[4] = {};
        std::memset(randVec, 0, 0x10);
        randVec[0] = -10.0f;                                         // 0xc1200000
        ::gamecore::AI_GetRandomCircleOfsXZ(10.0f, 15.0f, randVec);  // 4013f068 jal 0x4018bfb0

        // VU0: position = saved_pos + random_offset (vadd.xyz)
        vec4f pos = load(originPos);
        vec4f rnd = {randVec[0], randVec[1], randVec[2], randVec[3]};
        pos = vadd(pos, rnd);
        store(basePos, pos);

        // Generate random direction vector in [-1,1] range
        float f = ::kernel::iosGetRandom();
        node->baseDir[0] = f * 2.0f - 1.0f;
        f = ::kernel::iosGetRandom();
        node->baseDir[1] = f * 2.0f - 1.0f;
        f = ::kernel::iosGetRandom();
        node->baseDir[2] = f * 2.0f - 1.0f;
        reinterpret_cast<int32_t&>(node->baseDir[3]) = 0;

        // VU0: normalize the random direction
        const vec4f dir = load(baseDir);
        store(baseDir, vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir)))));
    } else {
        int32_t idx = pointIndex % count;
        int32_t offset = idx * 0x40;
        const int32_t geoBase = tentacle->damagePoints;
        const int32_t geoHandle = static_cast<int32_t>(static_cast<uint32_t>(geoBase) + static_cast<uint32_t>(offset));
        ::manager::GetGeometryPointerPosition(
            reinterpret_cast<float*>(basePos),
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoHandle)));
        const uint8_t* dataPtr = reinterpret_cast<const uint8_t*>(::manager::GetGeometryPointerSurfacePlane(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoHandle))));
        uint64_t d0 = *reinterpret_cast<const uint64_t*>(dataPtr);
        uint64_t d1 = *reinterpret_cast<const uint64_t*>(dataPtr + 8);
        *reinterpret_cast<uint64_t*>(&node->baseDir[0]) = d0;
        *reinterpret_cast<uint64_t*>(&node->baseDir[2]) = d1;
    }

    // Copy basis dir to stack for later matrix construction
    uint8_t stackBasis[16];
    uint64_t basisLo = *reinterpret_cast<uint64_t*>(&node->baseDir[0]);
    uint64_t basisHi = *reinterpret_cast<uint64_t*>(&node->baseDir[2]);
    *reinterpret_cast<uint64_t*>(stackBasis) = basisLo;
    *reinterpret_cast<uint64_t*>(stackBasis + 8) = basisHi;

    // VU0: direction_to_target = offset_pos - target_pos, normalize
    uint8_t stackDir[16];
    vec4f offPos = load(basePos);
    vec4f target = load(targetPos);
    vec4f toTarget = vmove_xyz(offPos, vsub(offPos, target));
    store(stackDir, toTarget);

    const vec4f dirVec = load(stackDir);
    store(stackDir, vmove_xyz(dirVec, vmulq(dirVec, vrsqrt(VF00.w, dot3(dirVec, dirVec)))));

    // VU0: cross1 = basis_dir × dir_to_target
    uint8_t stackCross1[16];
    vec4f basisDir = load(stackBasis);
    vec4f targDir = load(stackDir);
    vec4f cr = cross3(basisDir, targDir);
    store(stackCross1, cr);

    // VU0: normalize cross1
    const vec4f cross1 = load(stackCross1);
    store(stackCross1, vmove_xyz(cross1, vmulq(cross1, vrsqrt(VF00.w, dot3(cross1, cross1)))));

    // VU0: cross2 = cross1_norm × basis_dir
    uint8_t stackCross2[16];
    vec4f cross1n = load(stackCross1);
    vec4f cr2 = cross3(cross1n, basisDir);
    store(stackCross2, cr2);

    // Zero the w components of the three basis vectors
    cross1n.w = 0.0f;
    basisDir.w = 0.0f;
    vec4f cross2v = load(stackCross2);
    cross2v.w = 0.0f;

    vec4f globalRow = load(::ZeroPoint);

    float matrixData[16];
    matrixData[0] = cross1n.x;
    matrixData[1] = cross1n.y;
    matrixData[2] = cross1n.z;
    matrixData[3] = 0.0f;
    matrixData[4] = basisDir.x;
    matrixData[5] = basisDir.y;
    matrixData[6] = basisDir.z;
    matrixData[7] = 0.0f;
    matrixData[8] = cross2v.x;
    matrixData[9] = cross2v.y;
    matrixData[10] = cross2v.z;
    matrixData[11] = 0.0f;
    matrixData[12] = globalRow.x;
    matrixData[13] = globalRow.y;
    matrixData[14] = globalRow.z;
    matrixData[15] = globalRow.w;

    ::kernel::GetQuaternionFromMatrix(&node->orientQuat[0], matrixData);
}

// Exact port of updateAccelFromTargetPos (RETAIL GAMECORE 0x40145090)
// Name invented: not in the binary
// UPGRADED: mods -- updateAccelFromTargetPos is hookable
// UNRECOVERABLE: PS2 EABI independent GPR/FP pools — (uint8_t*, uint8_t*, uint8_t*, float, float)
// and (uint8_t*, float, float, uint8_t*, uint8_t*) compile to byte-identical PS2 code. CHOICE:
// pointers first to keep related parameters together, matching common patterns in this codebase.
//
// Callees (from XFF relocation table):
//   0x401283d0 = memset (reloc name) -> std::memset
//   0x4000cb18 = iosSetCameraMatrix (KERNEL)
//   0x40189bd8 = AI_CalcIntersectionCircleXZ (reloc name='AI_CalcIntersectionCircleXZ')
//   0x400113b0 = iosGetACosfExact (KERNEL acos, reloc name='iosGetACosfExact')
//   0x4018b5a0 = AI_GetAccelC3XYZ (reloc name='AI_GetAccelC3XYZ')
//   0x4018b2e8 = AI_GetAccelA3XYZ (reloc name='AI_GetAccelA3XYZ')
//   0x4018b450 = AI_GetAccelB3XYZ (reloc name='AI_GetAccelB3XYZ')
//
// Data refs (from XFF relocation table):
//   0x40033080 = ZeroPoint (reloc name='ZeroPoint', despite +0x10 stale DATA import decode)
//   XUnitVectorInv (0x4013f8d4 reloc name; the decoded 0x400330a0 is the stale +0x10 import address)
//   0x40209000 = gcGlobalVar (sect=5, symBase=0x40209000)
//
// node — work structure with position/scale data
// curveBytes — output structure (acceleration components, time ratio)
// targetPos — target position vector
// f12_arg, f13_arg: float parameters (radii or distances)
// returns: time ratio (out[0xa0])
inline float updateAccelFromTargetPos(::gamecore::DeathTentacleNodeWork* node, uint8_t* curveBytes,
                                      const uint8_t* targetPos, float f12_arg, float f13_arg) {
    AOM_MOD_HOOK(updateAccelFromTargetPos, node, curveBytes, targetPos, f12_arg, f13_arg);
    ::gamecore::DeathTentacleCurve* const curve = reinterpret_cast<::gamecore::DeathTentacleCurve*>(curveBytes);
    using namespace vu0;

    // Stack frame = 416 bytes
    alignas(16) float toTargetDir[4];
    alignas(16) float fwd[4];
    alignas(16) float up[4];
    alignas(16) float side[4];
    alignas(16) float circleCenter[4];
    alignas(16) float intersect1[4];
    alignas(16) float toTarget[4];
    alignas(16) float intersect2[4];
    alignas(16) float cameraMatrix[16];
    alignas(16) float invCameraMatrix[16];
    alignas(16) float eye[4];
    alignas(16) float intersectDir[4];

    float f21 = f12_arg;
    float f22 = f13_arg;
    float dist;
    float f2_angle = 0.0f;

    // memset sp+256 (16 bytes) to zero (0x4013f560..0x4013f598 jal 0x401283d0)
    std::memset(eye, 0, 16);

    const uint8_t* objPos = reinterpret_cast<uint8_t*>(&node->motion.targetPos[0]);  // s8

    eye[3] = 1.0f;  // lui at,0x3f80; mtc1; swc1 f0,268(sp)

    // vf5 = targetPos - objPos; store at s1 = sp+96 (0x4013f5b8..0x4013f5c8)
    vec4f vf5 = vsub(load(targetPos), load(objPos));
    float* s1 = toTarget;
    store(s1, vf5);

    toTarget[3] = 1.0f;  // 0x4013f5c8 swc1 f0,108(sp): f0 still holds the 1.0 from 0x4013f5ac

    // Normalize vf5 → length in f20 (0x4013f5cc..0x4013f5f8)
    vec4f vf7 = vmul(vf5, vf5);
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    dist = vsqrt(vf7.w);

    float invLen = ::vu0::ps2_div(1.0f, dist);
    vec4f vf6;
    vf6.x = vf6.y = vf6.z = vf6.w = invLen;
    vf5 = load(s1);
    vf5 = vmulbc_x(vf5, vf6);
    store(toTargetDir, vf5);  // normalized direction → sp+0

    // Load node[0x330], normalize → sp+0x10 (0x4013f610..0x4013f640)
    vec4f vf5_up = load(node->motion.targetVel);
    vf7 = vmul(vf5_up, vf5_up);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    vf5_up = vmove_xyz(vf5_up, vmulq(vf5_up, vrsqrt(VF00.w, vf7.w)));
    store(fwd, vf5_up);

    // Cross product: sp[0x10] × sp[0] → sp+0x20 (0x4013f644..0x4013f65c)
    vec4f vsp10 = load(fwd);
    vec4f sp0_vec = load(toTargetDir);
    acc = vopmula(vsp10, sp0_vec);
    vf7 = vopmsub(acc, sp0_vec, vsp10);
    vf7.w = 0.0f;
    store(up, vf7);

    // Normalize sp[0x20] (0x4013f660..0x4013f680)
    vf5 = load(up);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));
    store(up, vf5);

    // Cross product: sp[0x20] × sp[0x10] → sp+0x30 (0x4013f684..0x4013f69c)
    vec4f vsp20 = load(up);
    vsp10 = load(fwd);
    acc = vopmula(vsp20, vsp10);
    vf7 = vopmsub(acc, vsp10, vsp20);
    vf7.w = 0.0f;
    store(side, vf7);

    ::kernel::iosSetCameraMatrix(cameraMatrix, eye, fwd, up);

    // Matrix transpose using VU0 integer shuffles (0x4013f6bc..0x4013f730)
    // The PS2 uses PEXTLW/PEXTUW/PCPYLD/PCPYUD to transpose; C++ direct transpose:
    float* matSrc = cameraMatrix;
    float* camDst = invCameraMatrix;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            camDst[r * 4 + c] = matSrc[c * 4 + r];
        }
    }
    camDst[15] = 1.0f;  // vadd.w vf29,vf29,vf0 sets row3.w = 1

    // Clamp f21 if 2*f21 > f20 (0x4013f734..0x4013f74c)
    if (dist < (f21 + f21)) {
        f21 = dist * 0.5f;
    }

    // sp[0x30] * f21 → sp+0x40 (0x4013f750..0x4013f760)
    vec4f vsp30 = load(side);
    vf6.x = vf6.y = vf6.z = vf6.w = f21;
    vf5 = vmulbc_x(vsp30, vf6);
    store(circleCenter, vf5);

    // sp[0x40] = objPos + sp[0x40] (0x4013f764..0x4013f770)
    vf5 = load(objPos);
    vec4f vsp40 = load(circleCenter);
    vf5.x += vsp40.x;
    vf5.y += vsp40.y;
    vf5.z += vsp40.z;
    store(circleCenter, vf5);

    // s1 = targetPos - sp[0x40] (0x4013f774..0x4013f780)
    vf5 = load(targetPos);
    vsp40 = load(circleCenter);
    vf5.x -= vsp40.x;
    vf5.y -= vsp40.y;
    vf5.z -= vsp40.z;
    store(s1, vf5);

    // Transform s1 through camDst matrix → s1 (0x4013f784..0x4013f7a8)
    vec4f vf8 = load(s1);
    vec4f row0 = load(camDst);
    vec4f row1 = load(camDst + 4);
    vec4f row2 = load(camDst + 8);
    vec4f row3 = load(camDst + 12);
    acc = vmulabc_x(row0, vf8);
    acc = vmaddabc_y(acc, row1, vf8);
    acc = vmaddabc_z(acc, row2, vf8);
    vec4f vf10 = vmaddbc_w(acc, row3, vf8);
    store(s1, vf10);

    toTarget[1] = 0.0f;  // sw zero,100(sp)

    // Length of s1 and derived f13 (0x4013f7b0..0x4013f7e4)
    vf7 = load(s1);
    vf7 = vmul(vf7, vf7);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    dist = vsqrt(vf7.w);

    float f13_local = dist * dist - f21 * f21;
    f13_local = ::vu0::ps2_sqrtf(f13_local);

    // AI_CalcIntersectionCircleXZ(sp+0x50, sp+0x70, ZeroPoint, s1, f21, f13) (0x4013f7e8..0x4013f804)
    int32_t intersectRes =
        gamecore::AI_CalcIntersectionCircleXZ(intersect1, intersect2, ::ZeroPoint, s1, f21,
                                              f13_local);  // ZeroPoint is kernel/math/ios_math_constants.h:50,
                                                           // GLOBAL scope -- `::kernel::` was C2039

    if (intersectRes > 0) {
        // Transform sp[0x50] through camDst → curve+0x60, then add sp[0x40] (0x4013f80c..0x4013f840)
        float* out60 = &curve->endPos[0];
        vf8 = load(intersect1);
        row0 = load(camDst);
        row1 = load(camDst + 4);
        row2 = load(camDst + 8);
        row3 = load(camDst + 12);
        acc = vmulabc_x(row0, vf8);
        acc = vmaddabc_y(acc, row1, vf8);
        acc = vmaddabc_z(acc, row2, vf8);
        vf10 = vmaddbc_w(acc, row3, vf8);
        store(out60, vf10);

        vf5 = load(out60);
        vsp40 = load(circleCenter);
        vf5.x += vsp40.x;
        vf5.y += vsp40.y;
        vf5.z += vsp40.z;
        store(out60, vf5);

        // curve[0x40] = targetPos - curve[0x60] (0x4013f848..0x4013f854)
        float* out40 = &curve->startAccel[0];
        vf5 = load(targetPos);
        vec4f vf6_out = load(out60);
        vf5.x -= vf6_out.x;
        vf5.y -= vf6_out.y;
        vf5.z -= vf6_out.z;
        store(out40, vf5);

        // Normalize curve[0x40] by f22 (0x4013f858..0x4013f898)
        vf7 = load(out40);
        vf7 = vmul(vf7, vf7);
        acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        float lenOut40 = vsqrt(vf7.w);

        float scaleVal = ::vu0::ps2_div(f22, lenOut40);
        vf5 = load(out40);
        vf6.x = vf6.y = vf6.z = vf6.w = scaleVal;
        vf5 = vmulbc_x(vf5, vf6);
        store(out40, vf5);
    }

    // Normalize sp[0x50] → sp+0x110 (0x4013f8b0..0x4013f8d0)
    vf5 = load(intersect1);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));
    store(intersectDir, vf5);

    {
        // 0x4013f8d4..0x4013f8fc: vaddbc.x.w makes vf7.x = 1; vaddabc.x.x / vmaddabc.x.y / vmaddbc.x.z.
        f2_angle = ::kernel::iosGetACosfExact(dot3(load(::XUnitVectorInv), load(intersectDir)));

        // Angle adjustment (0x4013f908..0x4013f92c)
        if (intersectDir[2] < 0.0f) {
            constexpr float TWO_PI = 0x1.921fb40000000p+2;  // 6.2831855 = 0x40c90fda
            f2_angle = TWO_PI - f2_angle;
        }
    }

    // curve[0x30] = node[0x330] * (node[0x354] / node[0x350]) (0x4013f930..0x4013f95c)
    {
        float val354 = node->prevTimeScale;
        float val350 = node->stateTimeScale;
        float ratio = ::vu0::ps2_div(val354, val350);

        vec4f obj330 = load(node->motion.targetVel);
        vf6.x = vf6.y = vf6.z = vf6.w = ratio;
        vf5 = vmulbc_x(obj330, vf6);
        store(curve->startVel, vf5);
    }

    // Copy objPos to curve+0x50 (0x4013f960..0x4013f968)
    {
        vec4f objPosVec = load(objPos);
        store(curve->startPos, objPosVec);
    }

    // Zero curve[0x70] (0x4013f96c)
    store(curve->endVel, VF00);

    // Calculate time ratio: (f21 * f2_angle) / f22 → curve[0xa0] (0x4013f970..0x4013f988)
    float timeRatio = ::vu0::ps2_div((f21 * f2_angle), f22);
    curve->curveTime = timeRatio;

    // Load gcGlobalVar[0x190] and scale; clamp timeRatio (0x4013f98c..0x4013f9b4)
    {
        float globalScale = gcGlobal()->animeDelta;
        float objScale = node->stateTimeScale;
        float combined = globalScale * objScale;
        curve->elapsedTime = combined;

        // 0x40145500 bc1tl: the swc1 f1,160(s2) slot raises the ratio to the floor when ratio < combined.
        if (timeRatio < combined) {
            curve->curveTime = combined;
            timeRatio = combined;
        }
    }

    // Three AI_GetAccel calls (0x4013f9b8..0x4013fa1c)
    {
        float time = curve->curveTime;
        float* out20 = &curve->accelC[0];
        float* out00 = &curve->accelA[0];
        float* out10 = &curve->accelB[0];
        float* out30 = &curve->startVel[0];
        float* out40 = &curve->startAccel[0];
        float* out50 = &curve->startPos[0];
        float* out60 = &curve->endPos[0];
        float* out70 = &curve->endVel[0];

        gamecore::AI_GetAccelC3XYZ(time, out20, out30, out40, out50, out60, out70);
        gamecore::AI_GetAccelA3XYZ(time, out00, out30, out50, out60, out70, out20);
        gamecore::AI_GetAccelB3XYZ(time, out10, out30, out40, out50, out60, out20);
    }

    // Epilogue: restore registers, return timeRatio in f0 (0x4013fa20..0x4013fa5c)
    return curve->curveTime;
}

// Exact port of aiAccelWorkInit (RETAIL GAMECORE 0x40144240)
// Name invented: not in the binary
// UPGRADED: mods -- aiAccelWorkInit is hookable
inline void aiAccelWorkInit(::gamecore::DeathTentacleMotion* param) {
    AOM_MOD_HOOK(aiAccelWorkInit, param);
    using namespace vu0;

    // vf0 stores to 33 quadword offsets
    store(param->curve00.accelA, VF00);
    store(param->curve00.accelB, VF00);
    store(param->curve00.accelC, VF00);
    store(param->curve00.startVel, VF00);
    store(param->curve00.startAccel, VF00);
    store(param->curve00.startPos, VF00);
    store(param->curve00.endPos, VF00);
    store(param->curve00.endVel, VF00);
    store(param->curve00.position, VF00);
    store(param->curve00.velocity, VF00);

    // Constant float 0x3d08ab85
    constexpr float kInitFloat = 0x1.11570a0000000p-5f;  // 0x3D08AB85

    // First group: offset 160 zero, offset 164 float
    reinterpret_cast<uint32_t&>(param->curve00.curveTime) = 0;
    param->curve00.elapsedTime = kInitFloat;

    store(param->curveB0.accelA, VF00);
    store(param->curveB0.accelB, VF00);
    store(param->curveB0.accelC, VF00);
    store(param->curveB0.startVel, VF00);
    store(param->curveB0.startAccel, VF00);
    store(param->curveB0.startPos, VF00);
    store(param->curveB0.endPos, VF00);
    store(param->curveB0.endVel, VF00);
    store(param->curveB0.position, VF00);
    store(param->curveB0.velocity, VF00);

    // Second group: offset 336 zero, offset 340 float
    reinterpret_cast<uint32_t&>(param->curveB0.curveTime) = 0;
    param->curveB0.elapsedTime = kInitFloat;

    store(param->curve160.accelA, VF00);
    store(param->curve160.accelB, VF00);
    store(param->curve160.accelC, VF00);
    store(param->curve160.startVel, VF00);
    store(param->curve160.startAccel, VF00);
    store(param->curve160.startPos, VF00);
    store(param->curve160.endPos, VF00);
    store(param->curve160.endVel, VF00);
    store(param->curve160.position, VF00);
    store(param->curve160.velocity, VF00);

    // Third group: offset 512 zero, offset 516 float
    reinterpret_cast<uint32_t&>(param->curve160.curveTime) = 0;
    param->curve160.elapsedTime = kInitFloat;

    store(param->targetPos, VF00);
    store(param->targetVel, VF00);
    store(param->originPos, VF00);

    // Final zeros
    reinterpret_cast<uint32_t&>(param->targetDist) = 0;
    param->curPointIndex = 0;
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
