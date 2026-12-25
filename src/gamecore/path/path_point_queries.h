#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"
#include "../camera/cameraman_struct.h"
#include "../math/time_inter.h"  // CalcDistancePointAnd2Point (0x40162da0)
#include "../math/point_line_distance.h"
#include "../../manager/ai/point_data.h"        // getPointData (0x402E3C80), getLineData (0x402E3D18)
#include "../../manager/ai/line_data_header.h"  // getConnectLineArray (0x402E3CC0)

#include "path_work_ops.h"
#include "../ui/time_attack_end.h"
#include "../ai/interest_work.h"
#include "../ai/delete_human_ctrl_work.h"
#include "user_path_work_struct.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"
#include "path_point_data_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// Exact port of check_distance_within_range (PREVIEW GAMECORE 0x401DC218)
// Name invented: not in the binary
// UPGRADED: mods -- check_distance_within_range is hookable
inline int32_t check_distance_within_range(const float* point, const float* lineA, const float* lineB, float maxDist) {
    AOM_MOD_HOOK(check_distance_within_range, point, lineA, lineB, maxDist);
    float lineDist = ::gamecore::CalcDistancePointAnd2Point(point, lineA, lineB);

    int32_t inRange = 1;

    // 401dc230 mtc1 zero,f0 / 401dc234 c.ole.s f0,f1 / 401dc238 bc1f 0x401dc24c:
    //   take the "return 0" path when the ordered test (0.0 <= distance) is false
    //   (distance < 0.0, or unordered/NaN)
    if (!(0.0f <= lineDist)) {
        return 0;
    }

    if (lineDist <= maxDist) {
        return inRange;
    }

    // fall-through: 401dc24c daddu v0,zero,zero
    return 0;
}

extern void* getGoalPointDataByAreaIdx(void* work, uint32_t idx, int32_t areaIdx);
extern void* getChildSubPointIdxArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
// Forward declarations - path/attainment functions
extern void* getSubPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
namespace gamecore {
void setUserPathMode(int userPathWork, uint32_t mode);
}
extern intptr_t getPathInfo(void* work);

// Exact port of getPointPosFromEvent (PREVIEW GAMECORE 0x401DB708):
// UPGRADED: mods -- getPointPosFromEvent is hookable
inline std::int32_t getPointPosFromEvent(int pathInfo, int16_t eventId, void* outPos) {
    AOM_MOD_HOOK(getPointPosFromEvent, pathInfo, eventId, outPos);
    intptr_t table = getPathInfo(reinterpret_cast<void*>(static_cast<intptr_t>(pathInfo)));
    const ::gamecore::PathInfo* const info = reinterpret_cast<const ::gamecore::PathInfo*>(table);
    int32_t count = info->entryCount;
    intptr_t point = 0;

    for (int32_t i = 0; i < count; ++i) {
        // A 4-byte word under a beql-on-zero test of the register: no ps2ptr, or the test goes dead.
        void* list = reinterpret_cast<void*>(static_cast<std::uintptr_t>(info->rec00[i].pointDataHeader.addr));
        if (list == nullptr) {
            continue;
        }

        uint32_t listCount = *reinterpret_cast<uint32_t*>(list);
        for (uint32_t j = 0; j < listCount; ++j) {
            // Binary (401db540): jal getPointData (MANAGER 0x402E3C80)
            uint8_t* pointPtr = manager::getPointData(static_cast<uint8_t*>(list), static_cast<int32_t>(j));
            point = reinterpret_cast<intptr_t>(pointPtr);
            if (point != 0 && eventId == reinterpret_cast<const ::gamecore::PathPointData*>(point)->eventId) {
                std::memcpy(outPos, reinterpret_cast<void*>(point), 0x10);
                return 1;
            }
        }
    }

    return 0;
}

// Identified as: set_attainment_from_subpoint
// Exact port of set_attainment_from_subpoint (RETAIL GAMECORE 0x401FCBB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD808 -- user path work offsets
// UPGRADED: mods -- set_attainment_from_subpoint is hookable
//   Gets subpoint data using the two path-work indices (preview +0x3c6c / +0x3c5c),
//   then calls setAttainmentPos and setUserPathMode if data is valid.
inline void set_attainment_from_subpoint(void* pathWorkAddr) {
    AOM_MOD_HOOK(set_attainment_from_subpoint, pathWorkAddr);
    ::gamecore::UserPathWorkEx* const pathWorkEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(pathWorkAddr);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkAddr);
    ::gamecore::UserPathWorkEx* base = pathWorkEx;

    uint32_t idx1 = static_cast<uint32_t>(base->childSubPointIdx);
    uint32_t idx2 = static_cast<uint32_t>(base->gpAreaType);

    intptr_t data = reinterpret_cast<intptr_t>(getSubPointDataByAreaIdx(pathWork, idx1, idx2));
    if (data != 0) {
        ::gamecore::setAttainmentPos(reinterpret_cast<intptr_t>(pathWorkAddr), reinterpret_cast<const void*>(data));
        ::gamecore::setUserPathMode(static_cast<int>(reinterpret_cast<intptr_t>(pathWorkAddr)),
                                    ::gamecore::kUserPathModeAttain);
    }
}

// Exact port of findClosestWaypointByFlag (RETAIL GAMECORE 0x401FCA78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD6D0 -- identical apart from relocations; the .rodata seed is the retail 0x40233B64
// UPGRADED: mods -- findClosestWaypointByFlag is hookable
//   Finds the closest waypoint/path node to a reference position that meets criteria.
//   Loops through a list of nodes, calculates distance from reference point (offset 0x134 in param2),
//   and returns the index of the closest node with flag 0x1 set. Returns -1 if none found.
inline int16_t findClosestWaypointByFlag(void* param1, void* param2, void* param3, void* param4) {
    AOM_MOD_HOOK(findClosestWaypointByFlag, param1, param2, param3, param4);
    ::gamecore::UserPathWork* const param1Obj = reinterpret_cast<::gamecore::UserPathWork*>(param1);
    using namespace vu0;

    uint8_t* obj1 = static_cast<uint8_t*>(param1);
    ::manager::LayoutClass* obj2 = reinterpret_cast<::manager::LayoutClass*>(param2);
    uint8_t* obj3 = static_cast<uint8_t*>(param3);

    // .rodata 0x40233B64 holds 0x7FFFFFFF: FLT_MAX to the PS2 FPU, a NaN as a host float.
    float min_distance = ::vu0::detail_vu0::flushIn(*reinterpret_cast<float*>(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::closestWaypointInitDist))));

    int16_t result = -1;

    // Get list data.  param3/param4 are the a1/a2 index pair (`daddu a1,s0,zero` /
    // `daddu a2,s3,zero` at 401dd718/401dd720); this host's void* spelling of them is lossy.
    void* list = getGoalPointDataByAreaIdx(param1, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param3)),
                                           static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param4)));
    if (!list) {
        return -1;
    }

    // Get node count
    intptr_t count = reinterpret_cast<intptr_t>(
        getChildSubPointIdxArrayByAreaIdx(param1Obj, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param3)),
                                          static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param4))));
    if (!count) {
        return -1;
    }

    // Get node array pointer
    uint32_t* list_data = reinterpret_cast<uint32_t*>(list);
    uint32_t node_count = reinterpret_cast<::gamecore::UserPathGoalPointData*>(list)->childSubPointCount;

    if (node_count == 0) {
        return -1;
    }

    // Reference position from param2 + 0x134
    vec4f ref_pos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj2->posPtr.addr));

    // Node array is at offset 0 in the count result
    int16_t* node_indices = reinterpret_cast<int16_t*>(count);

    // Loop through nodes
    for (uint32_t i = 0; i < node_count; i++) {
        int16_t node_idx = node_indices[i];

        // Get node data.  a1 is `lh a1,0(s0)` -- a SIGN-EXTENDED 16-bit index (401dd760).
        void* node = reinterpret_cast<void*>(
            getSubPointDataByAreaIdx(param1Obj, static_cast<uint32_t>(static_cast<int32_t>(node_idx)),
                                     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param4))));

        // Load node position (first 16 bytes)
        vec4f node_pos = load(node);

        // Calculate distance: vsub, vmul, dot product, sqrt
        vec4f diff = vsub(node_pos, ref_pos);
        float distance = vsqrt(dot3(diff, diff));  // vsqrt Q,vf7w

        // Check if this is closer
        if (distance < min_distance) {
            // Check flag at offset 0x10 in node
            uint32_t flags = static_cast<::gamecore::UserPathSubPointData*>(node)->flags;
            if (flags & ::gamecore::kPathSubPointClosestPick) {
                result = node_idx;
                min_distance = distance;
            }
        }
    }

    return result;
}

namespace gamecore {}

// Exact port of changedAPIndex (RETAIL GAMECORE 0x401FC7F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD448 -- user path work offsets
// UPGRADED: mods -- changedAPIndex is hookable
inline uint32_t changedAPIndex(void* charaObj, void* scrWork) {
    AOM_MOD_HOOK(changedAPIndex, charaObj, scrWork);
    uint8_t* work = static_cast<uint8_t*>(scrWork);
    ::gamecore::UserPathWorkEx* const workObj = reinterpret_cast<::gamecore::UserPathWorkEx*>(work);

    // 401dd454/58: a0 is still the caller's charaObj in the delay slot.
    uint8_t* layout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj)));

    int32_t arg2 = workObj->gpIdx;       // 401dd45c
    int32_t arg3 = workObj->gpAreaType;  // 401dd464

    // 401dd468/6c: (a0, a1, a2, a3) = (scrWork, layout, arg2, arg3)
    int16_t found =
        findClosestWaypointByFlag(work, reinterpret_cast<void*>(layout),
                                  reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(arg2))),
                                  reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(arg3))));

    int32_t recorded = workObj->subPointIdx;  // 401dd470

    // 401dd478 xor / 401dd480 sltu -- sign-extend `found` so the -1 "none" result fills the
    // whole 32-bit register, as `addiu v0,zero,-1` does in the binary.
    return (recorded ^ static_cast<int32_t>(found)) != 0 ? 1u : 0u;
}

// Exact port of computeScaledDirectionPos (RETAIL GAMECORE 0x401FCC10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD868 -- user path work offsets
// UPGRADED: mods -- computeScaledDirectionPos is hookable
inline void computeScaledDirectionPos(uint8_t* param1, uint8_t* param2Raw) {
    AOM_MOD_HOOK(computeScaledDirectionPos, param1, param2Raw);
    ::manager::LayoutClass* const param2 = reinterpret_cast<::manager::LayoutClass*>(param2Raw);
    ::gamecore::UserPathWorkEx* const param1Obj = reinterpret_cast<::gamecore::UserPathWorkEx*>(param1);
    void* node = getGoalPointDataByAreaIdx(param1, static_cast<uint32_t>(param1Obj->gpIdx), param1Obj->gpAreaType);
    if (node == nullptr) {
        return;
    }

    vu0::vec4f posB = vu0::load(node);
    vu0::vec4f dir =
        vu0::vsub(vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param2->posPtr.addr))), posB);
    dir.y = 0.0f;

    dir = vu0::normalize3(dir);  // 0x401dd8c4 vrsqrt Q,vf0w,vf7w; vmulq.xyz

    vu0::vec4f pos = vu0::vadd(vu0::vmulbc_xyz_x(dir, vu0::qmtc2(param1Obj->gpCalcDist)), posB);

    dir.w = 1.0f;  // 401dd90c swc1 f0,28(sp)
    pos.w = 1.0f;  // 401dd914 swc1 f0,12(sp)

    ::gamecore::setAttainmentPosAndDir(reinterpret_cast<intptr_t>(param1), &pos, &dir);
    ::gamecore::setUserPathMode(static_cast<int>(reinterpret_cast<intptr_t>(param1)), ::gamecore::kUserPathModeAttain);
}

namespace gamecore {
inline int32_t (*getDeadPointFilter(std::uintptr_t work))(void*, void*);
inline int64_t clipDeadPointRay(int32_t* out, float* pos, float* ray, int32_t group, int32_t (*filterCb)(void*, void*),
                                int32_t (*recCb)(void*, void*));
uint32_t pathJudgeFunc(int32_t collResult);
inline std::uint32_t getColiGroupByUserPathWork(std::uint8_t* obj);
}  // namespace gamecore

namespace manager {
int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params, int32_t dbConfig,
                                              int32_t (*filterCb)(void*, void*),
                                              int32_t (*preCb)(void*, void*, void*, void*, float),
                                              int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                              void* userArg);
extern std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                                      unsigned long long layoutHandle, int cb1, int cb2, int cb3,
                                                      int cbParam);
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}  // namespace manager

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace gamecore {

// Exact port of pathDetectCollision2 (RETAIL GAMECORE 0x401F9F48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DACB0 -- takes the path work first (dead-pos
// filter, retail judge); a zero collision group returns 0 without a probe
// UPGRADED: mods -- pathDetectCollision2 is hookable
inline bool pathDetectCollision2(std::uint8_t* work, float* outPos, const float* from, const float* to,
                                 std::uint32_t coliGroup) {
    AOM_MOD_HOOK(pathDetectCollision2, work, outPos, from, to, coliGroup);
    using namespace vu0;

    if (coliGroup == 0) {
        return false;
    }
    alignas(16) std::uint8_t outHit[80];  // sp+16; hit position at +0x40
    if (::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(outHit), const_cast<float*>(from), const_cast<float*>(to),
            static_cast<std::int32_t>(coliGroup), getDeadPointFilter(reinterpret_cast<std::uintptr_t>(work)), nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&pathJudgeFunc), nullptr) == 0) {
        return false;
    }
    const vec4f back =
        vmulbc_xyz_x(normalize3(vsub(load(from), load(outHit + 0x40))), vec4f{0x1.999998p-4f, 0.0f, 0.0f, 0.0f});
    vec4f p = vadd(load(outHit + 0x40), back);
    p.w = 1.0f;
    store(outPos, p);
    return true;
}
// Exact port of pathDetectCollision (RETAIL GAMECORE 0x401F9E38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DABC8 -- takes the path work first (dead-pos
// filter, retail judge); a zero collision group returns 0 without a probe
// UPGRADED: mods -- pathDetectCollision is hookable
inline bool pathDetectCollision(std::uint8_t* work, float* outPos, const float* from, const void* to,
                                std::uint32_t coliGroup) {
    AOM_MOD_HOOK(pathDetectCollision, work, outPos, from, to, coliGroup);
    using namespace vu0;

    if (coliGroup == 0) {
        return false;
    }
    alignas(16) std::uint8_t outHit[80];  // sp+16; hit position at +0x40
    if (::manager::ClipCollisionDirectCallBackDoubleSide(
            reinterpret_cast<std::int32_t*>(outHit), static_cast<float*>(const_cast<void*>(to)),
            const_cast<float*>(from), static_cast<std::int32_t>(coliGroup), 2,
            getDeadPointFilter(reinterpret_cast<std::uintptr_t>(work)), nullptr, nullptr,
            reinterpret_cast<int32_t (*)(void*, void*)>(&pathJudgeFunc), nullptr) == 0) {
        return false;
    }
    const vec4f back =
        vmulbc_xyz_x(normalize3(vsub(load(from), load(outHit + 0x40))), vec4f{0x1.999998p-4f, 0.0f, 0.0f, 0.0f});
    vec4f p = vadd(load(outHit + 0x40), back);
    p.w = 1.0f;
    store(outPos, p);
    return true;
}
// Exact port of widePathCollisionDirect (RETAIL GAMECORE 0x401F6998)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DAD88 -- takes the path work: one centre probe
// through ClipCollisionDirectCallBackDoubleSide, then 2n side rays across the half width, and returns
// which side hit (0 none, 1 centre, 2/3 one side, 4/5 both sides by the nearer hit)
// UPGRADED: mods -- widePathCollisionDirect is hookable
inline intptr_t widePathCollisionDirect(float pathHalfWidth, std::uint8_t* work, void* startPosVoid, void* endPosVoid,
                                        std::int32_t rayCount, std::int32_t rayByRealCol, std::int32_t dbConfig) {
    AOM_MOD_HOOK(widePathCollisionDirect, pathHalfWidth, work, startPosVoid, endPosVoid, rayCount, rayByRealCol,
                 dbConfig);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    using namespace vu0;

    std::uint8_t* const startPos = static_cast<std::uint8_t*>(startPosVoid);
    std::uint8_t* const endPos = static_cast<std::uint8_t*>(endPosVoid);
    const std::int32_t areaType = workObj->areaIdx;
    int32_t (*const judge)(void*, void*) = reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc);

    alignas(16) std::uint8_t outHit[80];  // sp+16; the hit position is at +0x40 (sp+80)
    alignas(16) std::uint8_t dir[16];     // sp+96
    alignas(16) std::uint8_t sideA[16];   // sp+112
    alignas(16) std::uint8_t sideB[16];   // sp+128
    alignas(16) std::uint8_t offset[16];  // sp+144
    alignas(16) std::uint8_t probeA[16];  // sp+160
    alignas(16) std::uint8_t probeB[16];  // sp+176

    if (getPathColiGroupByType(areaType) == 0) {
        return 0;
    }
    const std::uint32_t coliGroup = getPathColiGroupByType(areaType);
    if (::manager::ClipCollisionDirectCallBackDoubleSide(
            reinterpret_cast<std::int32_t*>(outHit), reinterpret_cast<float*>(startPos),
            reinterpret_cast<float*>(endPos), static_cast<std::int32_t>(coliGroup), dbConfig,
            getDeadPointFilter(reinterpret_cast<std::uintptr_t>(work)), nullptr, nullptr, judge, nullptr) != 0) {
        return 1;
    }
    if (!(0.0f < pathHalfWidth)) {
        return 0;
    }
    if (rayCount <= 0) {
        return 0;
    }

    const std::int32_t sweepCount = rayCount * 2 + 1;
    std::uint32_t sweepGroup = getPathColiGroupByType(workObj->areaIdx);
    int32_t (*sweepJudge)(void*, void*) = judge;
    float nearDist = 0.0f;  // f22
    float farDist = 0.0f;   // f21
    bool hitFar = false;    // sp+208
    bool hitNear = false;   // sp+212

    store(dir, normalize3(vsub(load(endPos), load(startPos))));
    reinterpret_cast<float*>(dir)[3] = 1.0f;
    vec4f side = cross3(load(dir), load(::YUnitVector));
    side.w = 0.0f;
    store(dir, normalize3(side));
    reinterpret_cast<float*>(dir)[3] = 0.0f;

    vec4f off = load(dir);
    off.x *= -pathHalfWidth;
    off.y *= -pathHalfWidth;
    off.z *= -pathHalfWidth;
    store(offset, off);
    {
        vec4f a = load(startPos);
        vec4f b = load(endPos);
        a.x += off.x, a.y += off.y, a.z += off.z;
        b.x += off.x, b.y += off.y, b.z += off.z;
        store(sideA, a);
        store(sideB, b);
    }
    const float step = ::vu0::ps2_div(pathHalfWidth, static_cast<float>(rayCount));
    {
        vec4f d = load(dir);
        d.x *= step, d.y *= step, d.z *= step;
        store(dir, d);
    }
    if (rayByRealCol != 0) {
        sweepGroup = getColiGroupByUserPathWork(work);
        sweepJudge = aomcc_clip_ccdRecFn(workObj->realColJudgeFunc);
    }

    for (std::int32_t i = 0; i < sweepCount; ++i) {
        if (i == rayCount) {
            continue;
        }
        vec4f o = load(dir);
        const float fi = static_cast<float>(i);
        o.x *= fi, o.y *= fi, o.z *= fi;
        store(offset, o);
        {
            vec4f a = load(sideA);
            vec4f b = load(sideB);
            a.x += o.x, a.y += o.y, a.z += o.z;
            b.x += o.x, b.y += o.y, b.z += o.z;
            store(probeA, a);
            store(probeB, b);
        }
        reinterpret_cast<float*>(probeA)[3] = 1.0f;
        reinterpret_cast<float*>(probeB)[3] = 1.0f;
        if (::manager::ClipCollisionDirectCallBackDoubleSide(
                reinterpret_cast<std::int32_t*>(outHit), reinterpret_cast<float*>(probeA),
                reinterpret_cast<float*>(probeB), static_cast<std::int32_t>(sweepGroup), dbConfig,
                getDeadPointFilter(reinterpret_cast<std::uintptr_t>(work)), nullptr, nullptr, sweepJudge,
                nullptr) == 0) {
            continue;
        }
        const vec4f d = vsub(load(probeA), load(outHit + 0x40));
        const float dist = vsqrt(dot3(d, d));
        if (i < rayCount) {
            hitNear = true;
            nearDist = dist;
            i = rayCount;  // the far side starts at rayCount + 1
        } else {
            hitFar = true;
            farDist = dist;
            break;
        }
    }

    if (!hitFar) {
        return hitNear ? 3 : 0;
    }
    if (!hitNear) {
        return 2;
    }
    return (farDist < nearDist) ? 4 : 5;
}

// Exact port of pathWorkWideRayProbe (RETAIL GAMECORE 0x401FB820)
// Name invented: not in the binary
inline bool pathWorkWideRayProbe(std::uint8_t* work, void* startPos, void* endPos) {
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    return widePathCollisionDirect(workObj->pathRayWideDist, work, startPos, endPos, workObj->pathRayWide,
                                   workObj->rayByRealCol, 0) != 0;
}

// Exact port of pathWorkDirectRayProbe (RETAIL GAMECORE 0x401FB850)
// Name invented: not in the binary
inline int64_t pathWorkDirectRayProbe(std::uint8_t* work, void* startPos, void* endPos) {
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    alignas(16) std::uint8_t outHit[80];
    const std::uint32_t coliGroup = getPathColiGroupByType(workObj->areaIdx);
    return clipDeadPointRay(reinterpret_cast<std::int32_t*>(outHit), static_cast<float*>(startPos),
                            static_cast<float*>(endPos), static_cast<std::int32_t>(coliGroup),
                            getDeadPointFilter(reinterpret_cast<std::uintptr_t>(work)),
                            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc));
}

// Exact port of pathWorkRayProbe (RETAIL GAMECORE 0x401FB750)
// Name invented: not in the binary
inline int64_t pathWorkRayProbe(std::uint8_t* work, void* startPos, void* endPos) {
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    if (workObj->passageWideRay == 0) {
        return pathWorkDirectRayProbe(work, startPos, endPos);
    }
    return pathWorkWideRayProbe(work, startPos, endPos) ? 1 : 0;
}

// Exact port of pathWorkSelfColProbe (RETAIL GAMECORE 0x401FB8C8)
// Name invented: not in the binary
inline int64_t pathWorkSelfColProbe(::gamecore::UserPathWork* work, const void* startPos, void* endPos) {
    alignas(16) std::uint8_t outHit[80];
    const std::int32_t selfCol = work->selfCol;
    if (selfCol == 0) {
        return 0;
    }
    return ::manager::ClipCollisionDirectCallBackOneObj(
        outHit, static_cast<const float*>(startPos), static_cast<float*>(endPos),
        static_cast<unsigned long long>(static_cast<std::uint32_t>(selfCol)), 0, 0, 0, 0);
}

// Exact port of pathWorkHasWideRay (RETAIL GAMECORE 0x401FBCA0)
// Name invented: not in the binary
inline bool pathWorkHasWideRay(const ::gamecore::UserPathWork* work) {
    if (!(0.0f < work->pathRayWideDist)) {
        return false;
    }
    return work->pathRayWide > 0;
}

// Exact port of horsePathJudgeFunc (RETAIL GAMECORE 0x401FB910)
// Name invented: not in the binary
inline uint32_t horsePathJudgeFunc(int32_t collResult) {
    const int32_t attr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attr));
    const uint64_t top = value & ::manager::kCollisionAttrPath;         // 0x8000 << 46
    const uint64_t high = value & ::manager::kCollisionAttrEtcMask;     // 0xf800 << 20
    const uint64_t band = value & ::manager::kCollisionAttrCamOptMask;  // 0xf000 << 30
    const uint64_t low = value & ::manager::kCollisionAttrActionMask;

    if (top != 0) {
        return 0;
    }
    if (high == ::manager::kCollisionEtcHorseStopPasThrough || low == ::manager::kCollisionActHorseStandbyOn) {
        return 1;
    }
    if (low == ::manager::kCollisionActFallWall || low == ::manager::kCollisionActFlyWall ||
        low == ::manager::kCollisionActBirdWall || low == ::manager::kCollisionActThruByRolling) {
        return 0;
    }
    if (high == ::manager::kCollisionEtcHorseAt || high == ::manager::kCollisionEtcHorseAt2 ||
        high == ::manager::kCollisionEtcHorseOnlyStop || high == ::manager::kCollisionEtcCameraOnlyStop ||
        high == ::manager::kCollisionEtcArrowThrough) {
        return 0;
    }
    return (band != ::manager::kCollisionCamOptLeave) ? 1u : 0u;
}
}  // namespace gamecore

// Exact port of checkPathCollision (RETAIL GAMECORE 0x401FB040)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DC068 -- the wide-ray probe reads its width and
// ray count from the path work (pathWorkWideRayProbe); the float argument is gone
// UPGRADED: mods -- checkPathCollision is hookable
inline std::int32_t checkPathCollision(const float* startPos, const float* ptrCenter, const float* endPos,
                                       const ::gamecore::UserPathLineData* rangeRec, std::uint8_t* work) {
    AOM_MOD_HOOK(checkPathCollision, startPos, ptrCenter, endPos, rangeRec, work);
    if (::gamecore::pathWorkWideRayProbe(work, const_cast<float*>(startPos), const_cast<float*>(endPos))) {
        return 0;
    }
    const float range = rangeRec->width;
    return check_distance_within_range(endPos, startPos, ptrCenter, range);
}

// Exact port of pathCollisionWrapperVariant (RETAIL GAMECORE 0x401FB0C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DC140 -- the wide-ray probe reads its width and
// ray count from the path work (pathWorkWideRayProbe); the float argument is gone
// UPGRADED: mods -- pathCollisionWrapperVariant is hookable
inline std::int32_t pathCollisionWrapperVariant(const float* startPos, const float* ptrCenter, const float* endPos,
                                                const ::gamecore::UserPathLineData* rangeRec, std::uint8_t* work) {
    AOM_MOD_HOOK(pathCollisionWrapperVariant, startPos, ptrCenter, endPos, rangeRec, work);
    if (::gamecore::pathWorkWideRayProbe(work, const_cast<float*>(startPos), const_cast<float*>(endPos))) {
        return 0;
    }
    const float range = rangeRec->width;
    return check_distance_within_range(startPos, endPos, ptrCenter, range);
}
// Forward declarations - path query functions.  Both ARE ported: the bodies are the global-scope
// `inline void* f(void*, uint32_t, int32_t)` in path/point_data_by_area_idx.h.
// C++ linkage, matching those definitions.
extern void* getRootPointDataByAreaIdx(void* obj, uint32_t idx, int32_t areaIdx);
extern void* getChildGoalPointIdxArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);

// Exact port of findClosestPathNode (RETAIL GAMECORE 0x401FC938)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD590 -- user path work offsets
// UPGRADED: mods -- findClosestPathNode is hookable
inline int16_t findClosestPathNode(uint8_t* param1, uint8_t* param2, int32_t param3, int32_t param4, uint8_t* param5) {
    AOM_MOD_HOOK(findClosestPathNode, param1, param2, param3, param4, param5);
    ::gamecore::UserPathWorkEx* const param1PathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(param1);
    ::gamecore::UserPathWork* const param1Obj = reinterpret_cast<::gamecore::UserPathWork*>(param1);
    using namespace vu0;

    // Get path data structures via two dependency functions
    void* path_data1 = getRootPointDataByAreaIdx(param1, param3, param4);
    void* path_data2 = getChildGoalPointIdxArrayByAreaIdx(param1Obj, param3, param4);

    if (!path_data1 || !path_data2) {
        return -1;
    }

    // R5900 max-float sentinel at 0x4020F610 (rodata, sect=8 symBase=0x4020aba0 addend=0x4a70).
    float min_distance = 3.4028235e38f;  // R5900 0x7FFFFFFF
    int16_t closest_idx = -1;

    // Determine reference position source based on the GP select mode
    uint8_t* ref_src;
    if (param1PathEx->gpSelectMode != 0) {
        ref_src = param5;
    } else {
        ref_src = param2;
    }

    // Load reference position from +0x134 (128-bit aligned)
    vec4f ref_pos = load(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(ref_src)->posPtr.addr));

    // Get node count from path_data1+0x14
    int32_t node_count =
        static_cast<int32_t>(reinterpret_cast<::gamecore::UserPathRootPointData*>(path_data1)->childGoalPointCount);

    if (node_count == 0) {
        return -1;
    }

    // Node indices array (int16_t) from path_data2
    int16_t* node_indices = reinterpret_cast<int16_t*>(path_data2);

    // Loop through all nodes
    for (int32_t i = 0; i < node_count; i++) {
        int16_t node_idx = node_indices[i];

        // Get node data via getGoalPointDataByAreaIdx
        void* node = getGoalPointDataByAreaIdx(param1, node_idx, param4);

        // Load node position (first 16 bytes)
        vec4f node_pos = load(static_cast<uint8_t*>(node));

        // Calculate distance: diff = node_pos - ref_pos
        // vsub.xyzw vf7, vf5, vf6
        vec4f diff = vsub(node_pos, ref_pos);
        float distance = vsqrt(dot3(diff, diff));  // 0x401dd668 vsqrt Q,vf7w

        // Update minimum if closer
        if (distance < min_distance) {
            closest_idx = node_idx;
            min_distance = distance;
        }
    }

    return closest_idx;
}

inline int32_t comparePathNodeDistances(uint8_t* param1, uint8_t* param2, uint8_t* param3, int32_t param4,
                                        int32_t param5);

// Exact port of findClosestPathPoint (RETAIL GAMECORE 0x401FCE50)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DDAA8 -- user path work offsets
// UPGRADED: mods -- findClosestPathPoint is hookable
inline void findClosestPathPoint(uint8_t* param1, uint8_t* param2, uint8_t* param3) {
    AOM_MOD_HOOK(findClosestPathPoint, param1, param2, param3);
    ::gamecore::UserPathWorkEx* const param1PathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(param1);
    ::gamecore::UserPathWork* const param1Obj = reinterpret_cast<::gamecore::UserPathWork*>(param1);
    using namespace vu0;

    // Early exit if path system not active
    if (param1PathEx->gpReference == 0) {
        return;
    }

    // Load path indices from param1
    int32_t path_idx1 = param1PathEx->rootPointIdx;
    int32_t path_idx2 = param1PathEx->gpAreaType;

    // Get path data structures
    void* path_data1 = getRootPointDataByAreaIdx(param1, path_idx1, path_idx2);
    void* path_data2 = getChildGoalPointIdxArrayByAreaIdx(param1Obj, path_idx1, path_idx2);

    // R5900 max-float sentinel. reloc @0x401ddb18/0x401ddb20, sym_idx=3, sect=8,
    // symBase=0x4020aba0, addend=0x4a7c -> truetarget=0x4020f61c (rodata word 0x7FFFFFFF).
    // A DIFFERENT cell from the one findClosestPathNode uses above (0x4020F610).
    float min_distance = 3.4028235e38f;  // R5900 0x7FFFFFFF
    int32_t closest_idx = -1;            // s5, from lh: sign-extended, stored with sw

    // 0x401fced4: missing path data still runs the state update below with -1.
    if (path_data1 != nullptr && path_data2 != nullptr) {
        uint8_t* ref_src = param2;
        if (param1PathEx->gpSelectMode != 0) {
            ref_src = param3;
        }
        vec4f ref_pos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
            reinterpret_cast<const ::manager::LayoutClass*>(ref_src)->posPtr.addr));

        const int16_t* node_indices = reinterpret_cast<const int16_t*>(path_data2);
        for (uint32_t i = 0; i < reinterpret_cast<::gamecore::UserPathRootPointData*>(path_data1)->childGoalPointCount;
             i++) {  // sltu
            void* node = getGoalPointDataByAreaIdx(param1, node_indices[i], path_idx2);
            vec4f diff = vsub(load(static_cast<uint8_t*>(node) + 0), ref_pos);
            float distance = vsqrt(dot3(diff, diff));  // 0x401ddb90 vsqrt Q,vf7w
            if (distance < min_distance) {
                closest_idx = node_indices[i];
                min_distance = distance;
            }
        }
    }

    int32_t* const stored = &param1PathEx->gpIdx;
    int32_t* const prev = &param1PathEx->gpRootPointIdx;
    const int32_t current_idx = param1PathEx->rootPointIdx;
    if (*prev != current_idx || *stored == -1 || *stored == closest_idx) {
        *prev = current_idx;
        *stored = closest_idx;
        return;
    }
    // comparePathNodeDistances (0x401DDC50) -- DEFINED BELOW in this file,
    // Resolved from R_MIPS_26 at vaddr=0x401ddbf8, truetarget=0x401ddc50
    if (comparePathNodeDistances(param1, param2, param3, *stored, closest_idx) != 0) {
        *stored = closest_idx;
        *prev = param1PathEx->rootPointIdx;  // 0x401fcfb0 re-read after the call
    }
}

// Exact port of init_camera_work_struct (RETAIL GAMECORE 0x401EE080)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D00E8 -- the 0x654-byte work block and its retail record sizes
// UPGRADED: mods -- init_camera_work_struct is hookable
inline void init_camera_work_struct(uint32_t* paramWords) {
    AOM_MOD_HOOK(init_camera_work_struct, paramWords);
    ::gamecore::GameCameraParam* const block = reinterpret_cast<::gamecore::GameCameraParam*>(paramWords);
    block->baseModeManager = 0;
    std::memset(&block->modeManager04, 0, sizeof(block->modeManager04));
    std::memset(&block->commonParam, 0, sizeof(block->commonParam));
    std::memset(block->rec1E0, 0, sizeof(block->rec1E0));
    std::memset(&block->rec2AC, 0, sizeof(block->rec2AC));
    std::memset(&block->rec330, 0, sizeof(block->rec330));
    std::memset(&block->rec400, 0, sizeof(block->rec400));
    std::memset(&block->rec4E4, 0, sizeof(block->rec4E4));
    std::memset(&block->rec5C8, 0, sizeof(block->rec5C8));
}

// Exact port of attainClosestChildSubPoint (RETAIL GAMECORE 0x401FCCE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD938 -- retail body: sub point lookups, no-data falls through
// UPGRADED: mods -- attainClosestChildSubPoint is hookable
inline void attainClosestChildSubPoint(uint8_t* param1, uint8_t* param2Raw) {
    AOM_MOD_HOOK(attainClosestChildSubPoint, param1, param2Raw);
    ::manager::LayoutClass* const param2 = reinterpret_cast<::manager::LayoutClass*>(param2Raw);
    ::gamecore::UserPathWorkEx* const param1PathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(param1);
    ::gamecore::UserPathWork* const param1Obj = reinterpret_cast<::gamecore::UserPathWork*>(param1);
    using namespace vu0;
    ::gamecore::UserPathWorkEx* const work = param1PathEx;

    const int32_t goal_idx = work->gpIdx;
    const int32_t area_idx = work->gpAreaType;
    uint8_t* const goal =
        static_cast<uint8_t*>(getGoalPointDataByAreaIdx(param1, static_cast<uint32_t>(goal_idx), area_idx));
    const int16_t* sub_idx = static_cast<const int16_t*>(
        getChildSubPointIdxArrayByAreaIdx(param1Obj, static_cast<uint32_t>(goal_idx), area_idx));
    float min_distance = 3.4028235e38f;  // rodata word 0x7FFFFFFF, R5900 max finite
    int32_t closest_idx = -1;

    if (goal != nullptr && sub_idx != nullptr) {
        for (uint32_t i = 0; i < reinterpret_cast<const ::gamecore::UserPathGoalPointData*>(goal)->childSubPointCount;
             ++i, ++sub_idx) {
            uint8_t* const sub = static_cast<uint8_t*>(
                getSubPointDataByAreaIdx(param1Obj, static_cast<uint32_t>(static_cast<int32_t>(*sub_idx)), area_idx));
            const vec4f ref_pos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(param2->posPtr.addr));
            const vec4f diff = vsub(load(sub), ref_pos);
            const float distance = vsqrt(dot3(diff, diff));
            if (distance < min_distance && (reinterpret_cast<const ::gamecore::UserPathSubPointData*>(sub)->flags &
                                            ::gamecore::kPathSubPointClosestPick) != 0) {
                closest_idx = *sub_idx;
                min_distance = distance;
            }
        }
    }

    work->subPointIdx = closest_idx;
    void* const result = getSubPointDataByAreaIdx(param1Obj, static_cast<uint32_t>(closest_idx), work->gpAreaType);
    if (result != nullptr) {
        ::gamecore::setAttainmentPos(reinterpret_cast<intptr_t>(param1), result);
        ::gamecore::setUserPathMode(static_cast<int>(reinterpret_cast<intptr_t>(param1)),
                                    ::gamecore::kUserPathModeAttain);
        work->exAttainMode = 0;
    }
}

// Exact port of comparePathNodeDistances (RETAIL GAMECORE 0x401FCFF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DDC50 -- user path work offsets
// UPGRADED: mods -- comparePathNodeDistances is hookable
inline int32_t comparePathNodeDistances(uint8_t* param1, uint8_t* param2, uint8_t* param3, int32_t param4,
                                        int32_t param5) {
    AOM_MOD_HOOK(comparePathNodeDistances, param1, param2, param3, param4, param5);
    ::gamecore::UserPathWorkEx* const param1Obj = reinterpret_cast<::gamecore::UserPathWorkEx*>(param1);
    using namespace vu0;

    // Get two path node pointers via helper function
    int32_t id1 = param1Obj->gpAreaType;
    void* node1 = getGoalPointDataByAreaIdx(param1, static_cast<uint32_t>(param4), id1);

    int32_t id2 = param1Obj->gpAreaType;
    void* node2 = getGoalPointDataByAreaIdx(param1, static_cast<uint32_t>(param5), id2);

    if (!node2) {
        return 1;
    }

    // Determine reference position source based on the GP select mode
    // Binary (401ddcb0/401ddcb4): loads from s4 (param3) or s3 (param2), NOT param4.
    uint8_t* ref_src;
    if (param1Obj->gpSelectMode == 0) {
        ref_src = param2;
    } else {
        ref_src = param3;
    }

    // Load reference position from +0x134 onto stack
    vec4f ref_pos = load(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(ref_src)->posPtr.addr));

    // Calculate distance from ref_pos to node1
    vec4f pos1 = load(static_cast<uint8_t*>(node1));
    vec4f diff1 = vsub(ref_pos, pos1);
    float dist1 = vsqrt(dot3(diff1, diff1));  // 0x401ddcdc vsqrt Q,vf7w

    // Calculate distance from ref_pos to node2
    vec4f pos2 = load(static_cast<uint8_t*>(node2));
    vec4f diff2 = vsub(ref_pos, pos2);
    float dist2 = vsqrt(dot3(diff2, diff2));  // 0x401ddd08 vsqrt Q,vf7w

    // Compare: return 1 if (dist1 - dist2) > 0.5
    float diff = dist1 - dist2;
    if (diff > 0.5f) {
        return 1;
    }
    return 0;
}

// Exact port of changedGPIndex (RETAIL GAMECORE 0x401FC778)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD3D0 -- user path work offsets
// UPGRADED: mods -- changedGPIndex is hookable
inline int32_t changedGPIndex(void* charaObj, void* scrWork, uint32_t targetObj) {
    AOM_MOD_HOOK(changedGPIndex, charaObj, scrWork, targetObj);
    uint8_t* const work = static_cast<uint8_t*>(scrWork);
    ::gamecore::UserPathWorkEx* const workObj = reinterpret_cast<::gamecore::UserPathWorkEx*>(work);

    uint8_t* const cls1 =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj)));  // 401dd3e8
    uint8_t* const cls2 = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj))));  // 401dd3f4

    // PS2 addresses are 32-bit; widen through uint32_t so no host pointer is truncated.
    uint8_t* const cls1Ptr = cls1;
    uint8_t* const cls2Ptr = cls2;

    const int16_t node = findClosestPathNode(  // 401dd410
        work,                                  // a0
        cls1Ptr,                               // a1
        workObj->rootPointIdx,                 // a2  401dd404
        workObj->gpAreaType,                   // a3  401dd408
        cls2Ptr);                              // t0  401dd414

    // a3 = lw [work+0x3C60] at 401dd42c. comparePathNodeDistances takes param4 as an
    // int32_t INDEX (its own arity evidence: 0x401ddc80 jal getGoalPointDataByAreaIdx
    // with a1 = a3), so pass the loaded value, not a pointer built from it.
    const int32_t field3C60 = static_cast<int32_t>(static_cast<uint32_t>(workObj->gpIdx));

    return comparePathNodeDistances(work, cls1Ptr, cls2Ptr, field3C60,  // 401dd43c tail j
                                    static_cast<int32_t>(node));        // t0  401dd430
}

// Exact port of evaluatePathEvent (RETAIL GAMECORE 0x401FB3B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DC478 -- user path work offsets; the facing test
// and best-dot accumulator moved to pathPointWithinDirAngle, the probe counter is new, and the
// probe runs through the dead-pos filter with the horse judge when the pass flag is set on area type 1
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- evaluatePathEvent is hookable
// The point record is read without a null test, as the binary does (page 0 through the shadow).
inline int32_t evaluatePathEvent(uint8_t* obj, int32_t pointIdx, uint32_t areaIdx, void* refPos, uint32_t mode,
                                 int32_t probe, uint32_t swapPos, int32_t* probeCount) {
    AOM_MOD_HOOK(evaluatePathEvent, obj, pointIdx, areaIdx, refPos, mode, probe, swapPos, probeCount);
    ::gamecore::UserPathWork* const objObj = reinterpret_cast<::gamecore::UserPathWork*>(obj);
    using namespace vu0;

    auto areaEntry = [objObj, areaIdx]() -> ::gamecore::PathAreaInfo* {
        const int32_t workAreaIdx = objObj->areaIdx;
        ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(objObj)[workAreaIdx];
        const int32_t n = area->entryCount;
        for (int32_t i = 0; i < n; ++i) {
            ::gamecore::PathAreaInfo* const e = &area->rec00[i];
            if (static_cast<uint32_t>(e->pathData->areaType) == areaIdx) {
                return e;
            }
        }
        return nullptr;
    };

    uint32_t pointData = 0;  // s1
    if (::gamecore::PathAreaInfo* const e = areaEntry()) {
        pointData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::getPointData(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(e->pointDataHeader.addr)), pointIdx)));
    }
    const uint32_t pointFlags = ::kernel::ps2mem::ps2ptr<const ::gamecore::PathPointData>(pointData)->routeFlags;
    if (mode == 0) {
        if ((pointFlags & 1) == 0) {
            return 0;
        }
    } else if (mode == 1) {
        if (objObj->forceRouteAttr == 0 && (pointFlags & 2) == 0) {
            return 0;
        }
    } else {
        return 0;
    }

    bool reachable = false;  // sp+124
    uint32_t lines = 0;      // s0, read without a null test
    if (::gamecore::PathAreaInfo* const e = areaEntry()) {
        lines = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::getConnectLineArray(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(e->pointDataHeader.addr)), pointIdx)));
    }
    const uint32_t wantFlag = (mode == 0) ? 1u : ((mode == 1) ? 2u : 0u);  // s5

    const uint32_t lineCount = ::kernel::ps2mem::ps2ptr<const ::gamecore::PathPointData>(pointData)->lineCount;
    for (uint32_t i = 0; i < lineCount; ++i) {
        uint32_t lineData = 0;
        if (::gamecore::PathAreaInfo* const e = areaEntry()) {
            lineData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::getLineData(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(e->lineDataHeader.addr)),
                static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<const uint16_t>(lines + i * 2u)))));
        }
        const uint32_t lineFlags = ::kernel::ps2mem::ps2ptr<const ::gamecore::PathLineData>(lineData)->routeFlags;
        if ((lineFlags & 4) != 0) {
            continue;
        }
        if ((wantFlag & lineFlags) != 0 || (mode == 1 && objObj->forceRouteAttr != 0)) {
            reachable = true;
            break;
        }
    }
    if (!reachable) {
        return 0;
    }
    if (probe == 0) {
        return 1;
    }

    int32_t (*judge)(void*, void*) = reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc);
    if (probeCount != nullptr) {
        *probeCount = *probeCount + 1;
    }
    alignas(16) uint8_t from[16];  // sp+80
    alignas(16) uint8_t to[16];    // sp+96
    const uint8_t* const pointPos = ::kernel::ps2mem::ps2ptr<const uint8_t>(pointData);
    if (swapPos == 0) {
        std::memcpy(from, refPos, 16);
        std::memcpy(to, pointPos, 16);
    } else {
        std::memcpy(from, pointPos, 16);
        std::memcpy(to, refPos, 16);
    }
    const int32_t areaType = objObj->areaIdx;
    if (swapPos != 0 && areaType == 1) {
        judge = reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::horsePathJudgeFunc);
    }
    alignas(16) uint8_t outHit[80];  // sp+0
    const uint32_t coliGroup = ::gamecore::getPathColiGroupByType(areaType);
    const int64_t hit = ::gamecore::clipDeadPointRay(
        reinterpret_cast<int32_t*>(outHit), reinterpret_cast<float*>(from), reinterpret_cast<float*>(to),
        static_cast<int32_t>(coliGroup), ::gamecore::getDeadPointFilter(reinterpret_cast<uintptr_t>(obj)), judge);
    return (hit != 0) ? 0 : 1;
}

// Exact port of pathPointWithinDirAngle (RETAIL GAMECORE 0x401FBA58)
// Name invented: not in the binary
// Returns 1 when the point lies inside the facing cone (or the cone is open, cos <= -1); otherwise
// 0, after folding its dot into the caller's best-dot accumulator.
// a1 is never read: the caller's position argument is dead here.
// UPGRADED: coop -- reads the area table of the player the path work belongs to
inline bool pathPointWithinDirAngle(::gamecore::UserPathWork* obj, int32_t pointIdx, uint32_t areaIdx, float minCos,
                                    float* bestDot, int32_t* bestPointIdx, int32_t* bestAreaIdx) {
    using namespace vu0;

    const int32_t workAreaIdx = obj->areaIdx;
    ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(obj)[workAreaIdx];
    const int32_t n = area->entryCount;
    uint32_t pointData = 0;
    for (int32_t i = 0; i < n; ++i) {
        ::gamecore::PathAreaInfo* const e = &area->rec00[i];
        if (static_cast<uint32_t>(e->pathData->areaType) == areaIdx) {
            pointData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::getPointData(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(e->pointDataHeader.addr)), pointIdx)));
            break;
        }
    }
    if (minCos <= -1.0f) {
        return true;
    }

    alignas(16) uint8_t toPoint[16];
    store(toPoint, normalize3(vsub(load(::kernel::ps2mem::ps2ptr<const uint8_t>(pointData)), load(obj->pos))));
    float dp;
    if (obj->angleStabilizeY != 0) {
        alignas(16) uint8_t a[16];
        alignas(16) uint8_t b[16];
        std::memcpy(b, obj->frontDir, 16);
        std::memcpy(a, toPoint, 16);
        reinterpret_cast<float*>(b)[1] = 0.0f;
        reinterpret_cast<float*>(a)[1] = 0.0f;
        store(a, normalize3(load(a)));
        store(b, normalize3(load(b)));
        dp = dot3(load(a), load(b));
    } else {
        dp = dot3(load(toPoint), load(obj->frontDir));
    }
    if (!(dp < minCos)) {
        return true;
    }
    if (bestDot == nullptr) {
        return false;
    }
    if (!(*bestDot < dp)) {
        return false;
    }
    *bestDot = dp;
    if (bestPointIdx != nullptr) {
        *bestPointIdx = pointIdx;
    }
    if (bestAreaIdx != nullptr) {
        *bestAreaIdx = static_cast<int32_t>(areaIdx);
    }
    return false;
}
