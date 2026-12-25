#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/kernel_decls.h"
#include "../../../kernel/math/ios_math_constants.h"
#include "../../../link/extern_c_forward_decls.h"

namespace manager {
int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params, int32_t dbConfig,
                                              int32_t (*filterCb)(void*, void*),
                                              int32_t (*preCb)(void*, void*, void*, void*, float),
                                              int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                              void* userArg);
}

namespace gamecore {

inline uintptr_t getPathColiGroup(uint32_t pathWork);
inline uint32_t pathJudgeFunc(int32_t collResult);  // game_util/collision_judge_funcs.h

// Exact port of getHitPosWayCollision (RETAIL GAMECORE 0x401FECA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DF930 -- degrees convert by one multiply with 0x3C8EFA35, and the probe passes pathJudgeFunc as its record callback
// UPGRADED: mods -- getHitPosWayCollision is hookable
inline int getHitPosWayCollision(uint32_t collisionDb, uint8_t* outPos, uint8_t* startPos, float scaleFactor) {
    AOM_MOD_HOOK(getHitPosWayCollision, collisionDb, outPos, startPos, scaleFactor);
    using namespace vu0;

    // Saved registers
    uint8_t* s0_startPos = startPos;
    uint8_t* s5_outPos = outPos;

    // Stack offsets
    uint32_t sp8;
    alignas(16) float sp10[16];
    alignas(16) uint8_t sp50[0x50];
    alignas(16) float spA0[4];
    alignas(16) float spB0[4];
    uint32_t spC0;
    uint8_t* s8_matrix = reinterpret_cast<uint8_t*>(sp10);   // sp+16: 4×4 matrix (64 bytes)
    uint8_t* s2_workVec = reinterpret_cast<uint8_t*>(spA0);  // sp+160: working vector
    uint8_t* s3_workVec2 = s2_workVec;
    uint8_t* s1_sampledPos = reinterpret_cast<uint8_t*>(spB0);  // sp+176: sampled position

    // Constants
    const float f22_d2r = 0x1.1df46ap-6f;              // 0x3C8EFA35
    const float f20_stepScale = 0x1.9999980000000p-4;  // 0x3DCCCCCC = 0.1f

    // 401df9a0 `mfc1 s4,f12` then 401dfa18 `qmtc2 s4,vf6`: the bit pattern of f12 reaches
    // vf6.x, which is read as a float, so this is just scaleFactor in lane x.
    const float s4_scaleInt = scaleFactor;

    // 401df99c `lq v0,0(s0)` / 401df9a4 `sq v0,0(s5)`
    std::memcpy(s5_outPos, s0_startPos, 16);

    const float* s7_tablePtr = &attainSweepAngleTable();
    // .rodata 0x40233BBC holds 0x7FFFFFFF: FLT_MAX to the PS2 FPU, a NaN as a host float.
    float f21_minDist = ::vu0::detail_vu0::flushIn(hitPosWayMinDistInit());

    // Store collision DB
    spC0 = collisionDb;

    // ===== Loop: s6 = 7 down to 0 inclusive (401dfad8 `bgez s6`) =====
    for (int dirsLeft = 7; dirsLeft >= 0; --dirsLeft) {
        // Load angle from table
        float f12_angle = *s7_tablePtr;
        f12_angle = f12_angle * f22_d2r;

        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(s8_matrix), f12_angle);

        // ===== VU0 SECTION 1: Mat4×vec4 transform =====

        vec4f vf8 = load(::ZDirVector);

        // Load matrix rows
        vec4f vf14 = load(s8_matrix + 0);
        vec4f vf15 = load(s8_matrix + 16);
        vec4f vf16 = load(s8_matrix + 32);
        vec4f vf17 = load(s8_matrix + 48);

        // Mat4×vec4: matrix × vf8 -> vf10
        vec4f vf10;
        vf10.x = vf14.x * vf8.x + vf15.x * vf8.y + vf16.x * vf8.z + vf17.x * vf8.w;
        vf10.y = vf14.y * vf8.x + vf15.y * vf8.y + vf16.y * vf8.z + vf17.y * vf8.w;
        vf10.z = vf14.z * vf8.x + vf15.z * vf8.y + vf16.z * vf8.z + vf17.z * vf8.w;
        vf10.w = vf14.w * vf8.x + vf15.w * vf8.y + vf16.w * vf8.z + vf17.w * vf8.w;

        store(s3_workVec2, vf10);

        // ===== VU0 SECTION 2: Broadcast multiply and add =====

        // Load result and broadcast multiply by scaleFactor
        vec4f vf5 = load(s3_workVec2);
        vec4f vf6 = {};
        vf6.x = s4_scaleInt;  // qmtc2 s4,vf6

        vf5.x = vf5.x * vf6.x;  // vmulbc.xyz.x - broadcast x component
        vf5.y = vf5.y * vf6.x;
        vf5.z = vf5.z * vf6.x;

        store(s1_sampledPos, vf5);

        // Add to start position
        vf5 = load(s1_sampledPos);
        vf6 = load(s0_startPos);
        vf5.x = vf5.x + vf6.x;
        vf5.y = vf5.y + vf6.y;
        vf5.z = vf5.z + vf6.z;

        store(s1_sampledPos, vf5);

        // ===== Collision check =====

        uintptr_t a3_coliGroup = getPathColiGroup(collisionDb);

        // Setup for collision callback
        uint8_t* a0_outBuf = sp50;
        uint8_t* a1_pos1 = s0_startPos;
        uint8_t* a2_pos2 = s1_sampledPos;
        uint32_t t0_type = 2;
        uint32_t t1 = 0, t2 = 0, t3 = 0;
        sp8 = 0;

        int result = static_cast<int>(::manager::ClipCollisionDirectCallBackDoubleSide(
            reinterpret_cast<int32_t*>(a0_outBuf), reinterpret_cast<float*>(a1_pos1), reinterpret_cast<float*>(a2_pos2),
            static_cast<int32_t>(a3_coliGroup), static_cast<int32_t>(t0_type),
            nullptr,                                                                  // filterCb (t1=0)
            nullptr,                                                                  // preCb (t2=0)
            nullptr,                                                                  // sweepCb (t3=0)
            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc),  // recCb (sp+0)
            nullptr));                                                                // userArg (sp+8=0)

        if (result != 0) {
            // ===== VU0 SECTION 3: Distance calculation =====

            uint8_t* v1_hitPos = sp50 + 0x40;

            // vsub.xyzw vf7,vf5,vf6 - difference vector
            vec4f vf5_start = load(s0_startPos);
            vec4f vf6_hit = load(v1_hitPos);
            const vec4f vf7 = vsub(vf5_start, vf6_hit);
            float distance = vsqrt(dot3(vf7, vf7));  // 0x401dfa90 vsqrt Q,vf7w over the vmulabc.w dot

            // cfc2 v0,vc22 - read Q result
            // mtc1 v0,f0
            float f0_distance = distance;

            // Compare with minimum distance
            if (f0_distance < f21_minDist) {
                f21_minDist = f0_distance;

                // ===== VU0 SECTION 4: Update output =====

                // Scale work vector by stepScale
                vf5 = load(s2_workVec);
                vf6 = {};
                vf6.x = f20_stepScale;  // mfc1 v0,f20 ; qmtc2 v0,vf6

                vf5.x = vf5.x * vf6.x;
                vf5.y = vf5.y * vf6.x;
                vf5.z = vf5.z * vf6.x;

                store(s2_workVec, vf5);

                // Add to hit position and store as output
                vf5 = load(v1_hitPos);
                vf6 = load(s2_workVec);
                vf5.x = vf5.x + vf6.x;
                vf5.y = vf5.y + vf6.y;
                vf5.z = vf5.z + vf6.z;

                store(s5_outPos, vf5);
            }
        }

        // `addiu s7,s7,4` in the bgez delay slot -- FOUR BYTES, i.e. one float.
        s7_tablePtr += 1;
    }

    // Check if minimum distance was updated
    float f0_finalCheck = ::vu0::detail_vu0::flushIn(hitPosWayMinDistInit());
    if (f21_minDist == f0_finalCheck) {
        return 0;  // No hit found
    }

    return 1;  // Hit found
}

}  // namespace gamecore
