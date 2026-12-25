#pragma once
#include "ik_work_class_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // IdentityQuaternion, ZUnitVector

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);

// ClipCollisionFinderCallBack -- MANAGER 0x402A09F0, reached from GAMECORE as the
// R_MIPS_26 sect=0 runtime IMPORT `jal 0x400a09f0`.  SIX arguments (a0-a3, t0-t1, all
// read before written) -- confirmed at this file's own call site 0x40131bfc.
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);
}  // namespace manager

namespace kernel {
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
}

namespace gamecore {

// Exact port of character_ikcolsearch (PREVIEW GAMECORE 0x40131B00):
// UPGRADED: mods -- character_ikcolsearch is hookable
inline uint32_t character_ikcolsearch(float rangeStart, float rangeEnd, uint64_t rayCtx, int32_t searchMode,
                                      const float* basePos, const float* axis, const float* rootPos,
                                      const float* localToWorld, const float* worldToLocal, uintptr_t directClip,
                                      uint32_t collDB) {
    AOM_MOD_HOOK(character_ikcolsearch, rangeStart, rangeEnd, rayCtx, searchMode, basePos, axis, rootPos, localToWorld,
                 worldToLocal, directClip, collDB);
    using namespace vu0;

    if (searchMode == 0) {
        static thread_local const std::uintptr_t s_temp1 = ::kernel::ps2mem::createPartition(16, 0x10);
        float* const temp1 = reinterpret_cast<float*>(s_temp1);
        alignas(16) float temp2[4];
        vec4f vf5 = load(axis);
        vec4f vf7 = qmtc2(rangeStart);
        vf5 = vmulbc_x(vf5, vf7);
        store(temp1, vf5);
        vf7 = load(basePos);
        vf5 = load(temp1);
        vf5 = vadd_xyz(vf7, vf5);
        store(temp1, vf5);
        vf5 = load(axis);
        vf7 = qmtc2(rangeEnd);
        vf5 = vmulbc_x(vf5, vf7);
        store(temp2, vf5);
        vf7 = load(basePos);
        vf5 = load(temp2);
        vf5 = vadd_xyz(vf7, vf5);
        store(temp2, vf5);
        if (directClip == 0) {
            return static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::ClipCollisionFinderCallBack(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uintptr_t>(rayCtx)), temp1,
                reinterpret_cast<const int32_t*>(temp2),
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collDB)),
                reinterpret_cast<void*>(&character_ikcolattrfilter), 0)));
        }
        return static_cast<uint32_t>(::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(static_cast<uintptr_t>(rayCtx)), temp1, temp2, static_cast<int32_t>(collDB),
            nullptr, nullptr, nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter),
            nullptr));
    }

    uint32_t noHit = 0;
    if (searchMode != 1)
        return noHit;

    float sideSign = 1.0f;
    vec4f vf5 = load(rootPos);
    vec4f vf7 = load(worldToLocal);
    vec4f vf8 = load(worldToLocal + 4);
    vec4f vf10 = load(worldToLocal + 8);
    vec4f vf13 = load(worldToLocal + 12);
    vec4f acc = vmulabc_x(vf7, vf5);
    acc = vmaddabc_y(acc, vf8, vf5);
    acc = vmaddabc_z(acc, vf10, vf5);
    vf5 = vmaddbc_w(acc, vf13, vf5);
    alignas(16) float temp_result1[4];
    store(temp_result1, vf5);

    vf5 = load(basePos);
    vf7 = load(worldToLocal);
    vf8 = load(worldToLocal + 4);
    vf10 = load(worldToLocal + 8);
    vf13 = load(worldToLocal + 12);
    acc = vmulabc_x(vf7, vf5);
    acc = vmaddabc_y(acc, vf8, vf5);
    acc = vmaddabc_z(acc, vf10, vf5);
    vf5 = vmaddbc_w(acc, vf13, vf5);

    alignas(16) float vf5Saved[4];
    store(vf5Saved, vf5);
    float savedX = vf5Saved[0];
    if (savedX < 0.0f)
        sideSign = -1.0f;

    static thread_local const std::uintptr_t s_bufA = ::kernel::ps2mem::createPartition(16, 0x10);
    {  // 0x40131c70..0x40131f5c
        alignas(16) float quatA[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatA,
            static_cast<std::int16_t>(0u - static_cast<uint32_t>(ps2_cvt_w_s(
                                               ps2_div(ps2_fmul(ps2_fmul(sideSign, rangeStart), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedA[4];
        store(combinedA, quat_mul(load(quatA), load(IdentityQuaternion)));
        alignas(16) float rotatedA[4];
        store(rotatedA, quat_matrix_mul(load(combinedA), load(vf5Saved)));
        alignas(16) float quatB[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatB,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(
                         ps2_div(ps2_fmul(ps2_fmul(sideSign, ps2_fmul(rangeStart, 0.5f)), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedB[4];
        store(combinedB, quat_mul(load(quatB), load(IdentityQuaternion)));
        alignas(16) float rotatedB[4];
        store(rotatedB, quat_matrix_mul(load(combinedB), load(vf5Saved)));
        float* const bufA = reinterpret_cast<float*>(s_bufA);
        alignas(16) float bufB[4];
        store(bufA, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedA)));
        store(bufB, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedB)));
        if (directClip == 0) {
            if (::manager::ClipCollisionFinderCallBack(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uintptr_t>(rayCtx)), bufA,
                    reinterpret_cast<const int32_t*>(bufB),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collDB)),
                    reinterpret_cast<void*>(&character_ikcolattrfilter), 0) != nullptr)
                return 1;
        } else if (::manager::ClipCollisionDirectCallBack(
                       reinterpret_cast<int32_t*>(static_cast<uintptr_t>(rayCtx)), bufA, bufB,
                       static_cast<int32_t>(collDB), nullptr, nullptr, nullptr,
                       reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter), nullptr) != 0) {
            return 1;
        }
    }

    {  // 0x40131f64..0x40132228
        alignas(16) float quatA[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatA,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(
                         ps2_div(ps2_fmul(ps2_fmul(sideSign, ps2_fmul(rangeStart, 0.5f)), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedA[4];
        store(combinedA, quat_mul(load(quatA), load(IdentityQuaternion)));
        alignas(16) float rotatedA[4];
        store(rotatedA, quat_matrix_mul(load(combinedA), load(vf5Saved)));
        alignas(16) float quatB[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatB,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(sideSign, 0.0f), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedB[4];
        store(combinedB, quat_mul(load(quatB), load(IdentityQuaternion)));
        alignas(16) float rotatedB[4];
        store(rotatedB, quat_matrix_mul(load(combinedB), load(vf5Saved)));
        float* const bufA = reinterpret_cast<float*>(s_bufA);
        alignas(16) float bufB[4];
        store(bufA, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedA)));
        store(bufB, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedB)));
        if (directClip == 0) {
            if (::manager::ClipCollisionFinderCallBack(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uintptr_t>(rayCtx)), bufA,
                    reinterpret_cast<const int32_t*>(bufB),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collDB)),
                    reinterpret_cast<void*>(&character_ikcolattrfilter), 0) != nullptr)
                return 1;
        } else if (::manager::ClipCollisionDirectCallBack(
                       reinterpret_cast<int32_t*>(static_cast<uintptr_t>(rayCtx)), bufA, bufB,
                       static_cast<int32_t>(collDB), nullptr, nullptr, nullptr,
                       reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter), nullptr) != 0) {
            return 1;
        }
    }

    {  // 0x40132230..0x401324f8
        alignas(16) float quatA[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatA,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(
                         ps2_div(ps2_fmul(ps2_fmul(sideSign, ps2_fmul(rangeEnd, 0.0f)), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedA[4];
        store(combinedA, quat_mul(load(quatA), load(IdentityQuaternion)));
        alignas(16) float rotatedA[4];
        store(rotatedA, quat_matrix_mul(load(combinedA), load(vf5Saved)));
        alignas(16) float quatB[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatB,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(
                         ps2_div(ps2_fmul(ps2_fmul(sideSign, ps2_fmul(rangeEnd, 0.5f)), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedB[4];
        store(combinedB, quat_mul(load(quatB), load(IdentityQuaternion)));
        alignas(16) float rotatedB[4];
        store(rotatedB, quat_matrix_mul(load(combinedB), load(vf5Saved)));
        float* const bufA = reinterpret_cast<float*>(s_bufA);
        alignas(16) float bufB[4];
        store(bufA, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedA)));
        store(bufB, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedB)));
        if (directClip == 0) {
            if (::manager::ClipCollisionFinderCallBack(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uintptr_t>(rayCtx)), bufA,
                    reinterpret_cast<const int32_t*>(bufB),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collDB)),
                    reinterpret_cast<void*>(&character_ikcolattrfilter), 0) != nullptr)
                return 1;
        } else if (::manager::ClipCollisionDirectCallBack(
                       reinterpret_cast<int32_t*>(static_cast<uintptr_t>(rayCtx)), bufA, bufB,
                       static_cast<int32_t>(collDB), nullptr, nullptr, nullptr,
                       reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter), nullptr) != 0) {
            return 1;
        }
    }

    {  // 0x40132500..0x401327c0
        alignas(16) float quatA[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatA,
            static_cast<std::int16_t>(
                0u - static_cast<uint32_t>(ps2_cvt_w_s(
                         ps2_div(ps2_fmul(ps2_fmul(sideSign, ps2_fmul(rangeEnd, 0.5f)), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedA[4];
        store(combinedA, quat_mul(load(quatA), load(IdentityQuaternion)));
        alignas(16) float rotatedA[4];
        store(rotatedA, quat_matrix_mul(load(combinedA), load(vf5Saved)));
        alignas(16) float quatB[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatB,
            static_cast<std::int16_t>(0u - static_cast<uint32_t>(ps2_cvt_w_s(
                                               ps2_div(ps2_fmul(ps2_fmul(sideSign, rangeEnd), 32768.0f), 180.0f)))),
            ::ZUnitVector);
        alignas(16) float combinedB[4];
        store(combinedB, quat_mul(load(quatB), load(IdentityQuaternion)));
        alignas(16) float rotatedB[4];
        store(rotatedB, quat_matrix_mul(load(combinedB), load(vf5Saved)));
        float* const bufA = reinterpret_cast<float*>(s_bufA);
        alignas(16) float bufB[4];
        store(bufA, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedA)));
        store(bufB, mat4_mul_vec4(load(localToWorld), load(localToWorld + 4), load(localToWorld + 8),
                                  load(localToWorld + 12), load(rotatedB)));
        if (directClip == 0) {
            if (::manager::ClipCollisionFinderCallBack(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uintptr_t>(rayCtx)), bufA,
                    reinterpret_cast<const int32_t*>(bufB),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collDB)),
                    reinterpret_cast<void*>(&character_ikcolattrfilter), 0) != nullptr)
                return 1;
        } else if (::manager::ClipCollisionDirectCallBack(
                       reinterpret_cast<int32_t*>(static_cast<uintptr_t>(rayCtx)), bufA, bufB,
                       static_cast<int32_t>(collDB), nullptr, nullptr, nullptr,
                       reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter), nullptr) != 0) {
            return 1;
        }
    }
    return 0;
}

}  // namespace gamecore
