#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector (KERNEL .rodata quad, preview 0x40033050)
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../path/coop_path_backend.h"

int32_t chkAttainExecOffsetData(float tolerance, const uint8_t* dataStruct, const uint8_t* targetPoint,
                                const ::manager::LayoutClass* layout, const uint8_t* offsetData,
                                const ::manager::CharacterClass* quatSource);

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
std::uint8_t* getPointData(std::uint8_t* array, std::int32_t index);
}  // namespace manager

namespace gamecore {

uint32_t pathJudgeFunc(int32_t collResult);
inline int64_t pathWorkRayProbe(std::uint8_t* work, void* startPos, void* endPos);
inline int64_t pathWorkDirectRayProbe(std::uint8_t* work, void* startPos, void* endPos);
inline bool pathWorkHasWideRay(const ::gamecore::UserPathWork* work);

}  // namespace gamecore

namespace gamecore {

// =============================================================================

// Exact port of validateTriangleGeometryForCollision (RETAIL GAMECORE 0x401F74F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8F90 -- user path work and character class
// offsets; the passed-node test honours the Y stabilizer, a mode-0 single entry with no temp-attain
// range is dropped at once, and the next-entry check uses the path work's ray probes
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- validateTriangleGeometryForCollision is hookable
inline int32_t validateTriangleGeometryForCollision(uint8_t* obj, ::manager::CharacterClass* ctx1,
                                                    ::manager::CharacterClass* ctx2) {
    AOM_MOD_HOOK(validateTriangleGeometryForCollision, obj, ctx1, ctx2);
    ::gamecore::UserPathWork* const objObj = reinterpret_cast<::gamecore::UserPathWork*>(obj);
    using namespace vu0;

    bool pass = false;  // s7
    int32_t count = objObj->passageCount;
    ::gamecore::PassageWork* const node = (count != 0) ? objObj->passages : nullptr;  // s3
    if (node == nullptr) {
        return 0;
    }

    if (!(static_cast<uint32_t>(count) < 2u)) {
        vec4f A = vsub(load(objObj->pos),
                       load(objObj->passageStartPos));                   // sp+16
        vec4f B = vsub(load(node->pos), load(objObj->passageStartPos));  // sp+0
        vec4f C = vsub(load(node->pos), load(objObj->pos));              // sp+32
        if (objObj->stabilizeY != 0) {
            A.y = 0.0f;
            B.y = 0.0f;
            C.y = 0.0f;
        }
        const float dotAA = dot3(A, A);
        const float dotBB = dot3(B, B);
        C = normalize3(C);
        B = normalize3(B);
        if (dot3(C, B) < 0.0f && dotBB < dotAA) {
            pass = true;
        }
    }

    const int32_t mode = objObj->userPathMode;
    count = objObj->passageCount;
    bool matrixPath = false;
    if (!(mode == kUserPathModeRoute && objObj->routeLock != 0)) {
        if (!(mode == kUserPathModeAttain && count == 1 && objObj->attainRange[5] == 0.0f)) {
            matrixPath = !(static_cast<uint32_t>(count) < 2u) || mode == kUserPathModeRoute;

            if (matrixPath) {
                alignas(16) uint8_t quat[16];  // sp+48
                std::memcpy(quat, ctx1->rootQuaternion, 16);
                if (objObj->stabilizeY != 0) {
                    ::kernel::StabilizeToYRotQuaternion(reinterpret_cast<float*>(quat));
                }
                vec4f r0, r1, r2;
                quat_matrix_rows(load(quat), r0, r1, r2);
                const vec4f p = vmove_w(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(ctx2->layout.posPtr.addr)), VF00);
                vec4f negT = vmulbc_xyz_x(p, vsubbc_w(VF00, VF00));
                negT.w = vsub(negT, negT).w;
                const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
                const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
                const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
                vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
                inv3.w = vsub(inv3, inv3).w;
                inv3.w = vadd(inv3, VF00).w;

                node->pos[3] = 1.0f;
                vec4f local = mat4_mul_vec4(inv0, inv1, inv2, inv3, load(node->pos));
                const float localY = local.y;
                local.y = 0.0f;
                const float radius = objObj->passageRange;
                if (!(!(dot3(local, local) <= ps2_fmul(radius, radius) &&
                        std::fabs(localY) <= objObj->passageRangeMax))) {
                    count = objObj->passageCount;
                    ::gamecore::PassageWork* const next =
                        (1u < static_cast<uint32_t>(count)) ? &objObj->passages[1] : nullptr;
                    if (next == nullptr) {
                        pass = true;
                    } else {
                        if (::gamecore::pathWorkRayProbe(obj, obj, next) == 0) {
                            pass = true;
                        } else {
                            if (::gamecore::pathWorkHasWideRay(objObj) != 0) {
                                count = objObj->passageCount;
                                if (::gamecore::pathWorkDirectRayProbe(
                                        obj, obj,
                                        (1u < static_cast<uint32_t>(count)) ? &objObj->passages[1] : nullptr) == 0) {
                                    count = objObj->passageCount;
                                    if (::gamecore::pathWorkRayProbe(
                                            obj, (0u < static_cast<uint32_t>(count)) ? objObj->passages : nullptr,
                                            (1u < static_cast<uint32_t>(count)) ? &objObj->passages[1] : nullptr) !=
                                        0) {
                                        pass = true;
                                    }
                                }
                            }
                        }
                    }
                }
            } else if (::chkAttainExecOffsetData(0.0f, obj, reinterpret_cast<const uint8_t*>(node), &ctx2->layout,
                                                 reinterpret_cast<const uint8_t*>(::ZeroVector),
                                                 ctx1) == ::gamecore::kAttainExecInside) {
                if (objObj->attainDirOn == 0 || objObj->attainRad == 0x1.921fb4p+1f ||  // 0x40490FDA
                    objObj->attainMode != 0) {
                    pass = true;
                } else {
                    vec4f r0, r1, r2;
                    quat_matrix_rows(load(ctx1->rootQuaternion), r0, r1, r2);
                    vec4f negT = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));
                    negT.w = vsub(negT, negT).w;
                    const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
                    const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
                    const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
                    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
                    inv3.w = vsub(inv3, inv3).w;
                    inv3.w = vadd(inv3, VF00).w;
                    vec4f dir = mat4_mul_vec4(inv0, inv1, inv2, inv3, load(objObj->attainDir));
                    dir.y = 0.0f;
                    dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));
                    const float angle = ::kernel::iosGetATan2fExact(dir.x, dir.z);
                    if (std::fabs(angle) < objObj->attainRad) {
                        pass = true;
                    }
                }
            }
        }
    }
    if (!pass) {
        return 0;
    }
    count = objObj->passageCount;
    if (count == 1 && objObj->attainLock != 0) {
        node->lock = static_cast<int16_t>(count);
        objObj->attainLock = 0;
    }
    if (node->lock != 0 && static_cast<uint32_t>(objObj->passageCount) < 2u) {
        return 0;
    }
    objObj->lastPassagePointIdx = node->pointIdx;
    objObj->lastPassageAreaIdx = node->areaIdx;
    objObj->nowPassagePointIdx = node->pointIdx;
    objObj->nowPassageAreaIdx = node->areaIdx;

    const int32_t cbFunc = objObj->passageCallBack;
    if (cbFunc != 0) {
        const int32_t areaIdx = objObj->areaIdx;
        const int32_t matchId = node->areaIdx;
        ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(objObj)[areaIdx];
        const int32_t n = area->entryCount;
        ::gamecore::PathAreaInfo* found = nullptr;
        for (int32_t i = 0; i < n; ++i) {
            ::gamecore::PathAreaInfo* const e = &area->rec00[i];
            if (e->pathData->areaType == matchId) {
                found = e;
                break;
            }
        }
        if (found != nullptr) {
            const uint8_t* const point = ::manager::getPointData(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(found->pointDataHeader.addr)), node->pointIdx);
            if (point != nullptr) {
                // The binary calls the code word with (+0x3C48 word, *(int16*)(point + 28)); no host
                // dispatch exists for it.
                ::kernel::name_registry::missingFunction("passage obj+0x3C44", static_cast<uint32_t>(cbFunc));
            }
        }
    }

    count = objObj->passageCount;
    if (count != 0) {
        if (count - 1 != 0) {
            ::gamecore::PassageWork* src = &objObj->passages[1];
            for (uint32_t i = 0;;) {
                uint64_t q[4];
                std::memcpy(q, src, 32);
                ++i;
                std::memcpy(src - 1, q, 32);
                (src - 1)->lock = 0;
                count = objObj->passageCount;
                ++src;
                if (!(i < static_cast<uint32_t>(count - 1))) {
                    break;
                }
            }
        }
        objObj->passageCount = count - 1;
    }
    {
        uint8_t cur[16];
        std::memcpy(cur, objObj->pos, 16);
        std::memcpy(objObj->tmpBasePos, cur, 16);
        objObj->attainSweepIdx = -1;
        std::memcpy(objObj->passageStartPos, cur, 16);
        if (objObj->userPathMode == kUserPathModeAttain && objObj->passageCount == 0) {
            objObj->wayFinish = 1;
        }
    }
    return 1;
}

}  // namespace gamecore
