#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../manager/collision/judge_volume_class.h"
#include <cstdint>
#include "../../manager/geometry/layout_class_struct.h"
#include <cmath>
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

constexpr uintptr_t ATTAIN_SWEEP_ANGLE_TABLE = cell::gamecore::attainSweepAngleTable;

// computeQuaternionCollisionTransform (0x401DE830) -- body in
// src/gamecore/collision/chk_curve_collision.h.
int32_t computeQuaternionCollisionTransform(float angle, uint8_t* obj, uint8_t* outVec, uint8_t* ctx1, uint8_t* ctx2,
                                            uint8_t* matSrc, uint8_t* dirSrc, uint8_t* posSrc, uint8_t* extraCtx);

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

// Exact port of calcAttainPosForAttainRange (RETAIL GAMECORE 0x401FD3B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DE028 -- user path work +0x3E0 / +0xA8; degrees to radians by one multiply (x * 0x3C8EFA35)
// UPGRADED: mods -- calcAttainPosForAttainRange is hookable
inline uint64_t calcAttainPosForAttainRange(int32_t* attainWork, void* outCompleted, void* outAttainPos,
                                            void* outAttainDir, void* targetPos, int64_t stabilizeYRot,
                                            int32_t allowSweep) {
    AOM_MOD_HOOK(calcAttainPosForAttainRange, attainWork, outCompleted, outAttainPos, outAttainDir, targetPos,
                 stabilizeYRot, allowSweep);
    using namespace vu0;

    // Each of the four fields below is an `lw` -- a 4-byte PS2 pointer. A host 8-byte read
    // would carry the neighbouring word in its upper half.
    uint8_t* base = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(*reinterpret_cast<uint32_t*>(&attainWork[0])));  // 401DE078 lw v0,0(a0)
    uint8_t* work = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(*reinterpret_cast<uint32_t*>(&attainWork[1])));  // 401DE07C lw s4,4(a0)
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    float* blk = &workObj->attainRange[0];
    int32_t backVolumeAddr =
        reinterpret_cast<const ::gamecore::BaseMoveWork*>(base)->backVolume;  // 401DE088 lw s6,36(v0)
    int32_t judgeObj = attainWork[2];                                         // 401DE08C/90
    uint8_t* obj = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(*reinterpret_cast<uint32_t*>(&attainWork[6])));  // 401DE094 lw s7,24(a0)
    *reinterpret_cast<int32_t*>(outCompleted) = 0;                                  // 401DE098

    float attainAngle = 0.0f;                    // 401DE074 mtc1 zero,f22
    if (blk[6] < 2.3561943f) {                   // 401DE0A0/A4/A8
        attainAngle = (blk[4] + blk[5]) * 0.5f;  // 401DE0B0..C8
    } else if (ABS(blk[2]) < 0.099999994f) {     // 401DE0D0..E8
        if (ABS(blk[0]) < 0.099999994f) {        // 401DE0F0..FC
            return 0;
        }
    }

    // 401DE104/108/110: one whole quadword out of *(obj+0x13C).
    alignas(16) float quatBuf[4];
    store(quatBuf,
          load(::kernel::ps2mem::ps2ptr<const uint8_t>(reinterpret_cast<::manager::LayoutClass*>(obj)->quatPtr.addr)));

    if (stabilizeYRot != 0) {                          // 401DE10C beq t1,zero
        ::kernel::StabilizeToYRotQuaternion(quatBuf);  // 401DE118 reloc name
    }

    float attainRange0 = blk[0];  // 401DE124 / 401DE12C

    bool skipApplyFlagTest = false;
    if (ABS(attainRange0) < 0.099999994f) {   // 401DE144 bc1fl -- delay nullified here
        if (workObj->attainSweepIdx == -1) {  // 401DE14C/50/54
            skipApplyFlagTest = true;
        }
    }

    if (skipApplyFlagTest || workObj->attainDirOn != 0) {  // 401DE148/15C/160
        alignas(16) float Q[4][4];                         // sp+64
        alignas(16) float M[4][4];                         // sp+0
        alignas(16) float worldDir[4];                     // sp+128
        alignas(16) float dirOut[4];                       // sp+144

        // ---- 401DE168..1E0: quaternion -> 3 rotation rows, object position as row 3 ----
        {
            uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
                reinterpret_cast<::manager::LayoutClass*>(obj)->posPtr.addr);  // 401DE168
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatBuf), r0, r1, r2);
            store(Q[0], r0);         // 401DE1CC
            store(Q[1], r1);         // 401DE1D0
            store(Q[2], r2);         // 401DE1D4
            vec4f p = load(posPtr);  // 401DE1D8
            p.w = 1.0f;              // 401DE1DC vmove.w vf4,vf0
            store(Q[3], p);          // 401DE1E0
        }

        // ---- 401DE1EC..24C: transpose rows 0-2, then translate by -row3 through it ----
        {
            vec4f row3 = load(Q[3]);  // 401DE1EC
            vec4f negPos = {-row3.x, -row3.y, -row3.z, 0.0f};
            vec4f c0 = {Q[0][0], Q[1][0], Q[2][0], 0.0f};  // 401DE20C..228 transpose
            vec4f c1 = {Q[0][1], Q[1][1], Q[2][1], 0.0f};
            vec4f c2 = {Q[0][2], Q[1][2], Q[2][2], 0.0f};
            vec4f t = mat4_mul_vec4(c0, c1, c2, vec4f{0.0f, 0.0f, 0.0f, 1.0f}, negPos);  // 401DE238..244
            t.w = 1.0f;                                                                  // 401DE248/24C
            store(M[0], c0);                                                             // 401DE250
            store(M[1], c1);                                                             // 401DE254
            store(M[2], c2);                                                             // 401DE258
            store(M[3], t);                                                              // 401DE25C
        }

        store(worldDir, mat4_mul_vec4(load(M[0]), load(M[1]), load(M[2]), load(M[3]),
                                      load(targetPos)));  // 401DE268..28C

        // 401DE290 is a SECOND load of +0xA0, not a reuse of the one that gated the block above.
        if (workObj->attainDirOn == 0) {
            if (worldDir[2] < 0.0f && backVolumeAddr != 0) {  // 401DE29C..2B4
                vec4f w0 = load(worldDir);                    // 401DE2C4
                vec4f d = vmulbc_x(w0, qmtc2(-1.0f));         // 401DE2B8..2CC
                d.w = w0.w;                                   // vmulbc.xyz leaves .w
                store(dirOut, d);                             // 401DE2D0
                dirOut[1] = 0.0f;                             // 401DE2DC
                dirOut[3] = 1.0f;                             // 401DE2E0
                store(dirOut, normalize3(load(dirOut)));      // 401DE2E4..304

                int32_t r1 = computeQuaternionCollisionTransform(
                    attainAngle, work, reinterpret_cast<uint8_t*>(outAttainPos),
                    reinterpret_cast<uint8_t*>(outAttainDir), obj, reinterpret_cast<uint8_t*>(Q),
                    reinterpret_cast<uint8_t*>(dirOut), reinterpret_cast<uint8_t*>(worldDir),
                    reinterpret_cast<uint8_t*>(targetPos));  // 401DE32C
                if (r1 != 0) {                               // 401DE334
                    // 401DE344 a0 = sp+176, the 96-byte block sp+176..sp+271.
                    int32_t judgeOut[24];
                    int32_t r2 = ::manager::CheckPositionInsideOfJudgeVolumeObject(
                        judgeOut,
                        judgeObj,  // 401DE33C lw a1,284(sp)
                        ::kernel::ps2mem::ps2ptr<const uint32_t>(
                            static_cast<uint32_t>(backVolumeAddr)),     // 401DE340 a2 = s6
                        reinterpret_cast<const float*>(outAttainPos));  // 401DE34C a3 = s8
                    if (r2 != 0) {                                      // 401DE350
                        return 1;                                       // 401DE358/35C
                    }
                }
            }
            store(dirOut, load(worldDir));  // 401DE360/364/368
        } else {
            // 401DE370..37C  a0 = sp+144 (out), a1 = sp+0 (M above), a2 = work+0xB0.
            ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(dirOut),
                                        *reinterpret_cast<const ::kernel::Mat4*>(M),
                                        *reinterpret_cast<const ::kernel::Mat4*>(workObj->attainDir));
        }

        dirOut[1] = 0.0f;                         // 401DE390
        dirOut[3] = 1.0f;                         // 401DE388/38C/394
        store(dirOut, normalize3(load(dirOut)));  // 401DE398..3B8

        int32_t r3 = computeQuaternionCollisionTransform(
            attainAngle, work, reinterpret_cast<uint8_t*>(outAttainPos), reinterpret_cast<uint8_t*>(outAttainDir), obj,
            reinterpret_cast<uint8_t*>(Q), reinterpret_cast<uint8_t*>(dirOut), reinterpret_cast<uint8_t*>(worldDir),
            reinterpret_cast<uint8_t*>(targetPos));  // 401DE3E0
        if (r3 != 0) {                               // 401DE3E8 -> 401DE414
            return 1;
        }
        if (workObj->attainDirOn != 0) {  // 401DE3F0/F4
            return 1;                     // 401DE3F8, a plain delay
        }
        if (allowSweep == 0) {  // 401DE3FC/400
            return 1;           // 401DE408
        }
    }

    {
        alignas(16) float Q[4][4];      // sp+64
        alignas(16) float M[4][4];      // sp+0
        alignas(16) float worldDir[4];  // sp+128
        alignas(16) float dirOut[4];    // sp+144

        *reinterpret_cast<int32_t*>(outCompleted) = 1;  // 401DE42C/434

        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatBuf), r0, r1, r2);
            store(Q[0], r0);                      // 401DE49C
            store(Q[1], r1);                      // 401DE4A0
            store(Q[2], r2);                      // 401DE4A4
            vec4f p = load(workObj->tmpBasePos);  // 401DE438/4A8
            p.w = 1.0f;                           // 401DE4AC
            store(Q[3], p);                       // 401DE4B0
        }

        {
            vec4f row3 = load(Q[3]);                           // 401DE4B8
            vec4f negPos = {-row3.x, -row3.y, -row3.z, 0.0f};  // 401DE4BC..4C4
            vec4f c0 = {Q[0][0], Q[1][0], Q[2][0], 0.0f};      // 401DE4D8..4F4
            vec4f c1 = {Q[0][1], Q[1][1], Q[2][1], 0.0f};
            vec4f c2 = {Q[0][2], Q[1][2], Q[2][2], 0.0f};
            vec4f t = mat4_mul_vec4(c0, c1, c2, vec4f{0.0f, 0.0f, 0.0f, 1.0f}, negPos);  // 401DE504..510
            t.w = 1.0f;                                                                  // 401DE514/518
            store(M[0], c0);                                                             // 401DE51C
            store(M[1], c1);                                                             // 401DE520
            store(M[2], c2);                                                             // 401DE524
            store(M[3], t);                                                              // 401DE528
        }

        store(worldDir, mat4_mul_vec4(load(M[0]), load(M[1]), load(M[2]), load(M[3]),
                                      load(targetPos)));  // 401DE530..554
        store(dirOut, load(worldDir));                    // 401DE558/564
        dirOut[3] = 1.0f;                                 // 401DE568
        dirOut[1] = 0.0f;                                 // 401DE56C
        store(dirOut, normalize3(load(dirOut)));          // 401DE570..590

        int32_t sweepIdx = workObj->attainSweepIdx;  // 401DE594
        if (sweepIdx < 0) {                          // 401DE5AC/5B8 slti + movn
            sweepIdx = 0;
        }

        alignas(16) float sweepMat[4][4];  // sp+176
        alignas(16) float sweepDir[4];     // sp+240

        for (int32_t i = 0; i < 8;) {
            float angle =
                *reinterpret_cast<const float*>(ATTAIN_SWEEP_ANGLE_TABLE + static_cast<uintptr_t>(sweepIdx) * 4) *
                __builtin_bit_cast(float, 0x3C8EFA35u);
            ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sweepMat), angle);  // 401DE5E8 reloc name

            store(sweepDir, mat4_mul_vec4(load(sweepMat[0]), load(sweepMat[1]), load(sweepMat[2]), load(sweepMat[3]),
                                          load(dirOut)));  // 401DE5F4..618

            int32_t r = computeQuaternionCollisionTransform(
                attainAngle, work, reinterpret_cast<uint8_t*>(outAttainPos), reinterpret_cast<uint8_t*>(outAttainDir),
                obj, reinterpret_cast<uint8_t*>(Q), reinterpret_cast<uint8_t*>(sweepDir),
                reinterpret_cast<uint8_t*>(worldDir),
                reinterpret_cast<uint8_t*>(targetPos));  // 401DE644
            i = i + 1;                                   // 401DE64C
            if (r != 0) {                                // 401DE654
                workObj->attainSweepIdx = sweepIdx;      // 401DE410
                return 1;                                // 401DE414/418
            }
            sweepIdx = (sweepIdx + 1) & 7;  // 401DE65C/664
        }
    }

    return 0;
}

#undef ABS
